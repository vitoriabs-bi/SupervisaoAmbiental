using System.Reflection;
using Microsoft.Extensions.Options;
using Microsoft.OpenApi.Models;
using SupervisaoAmbiental.Api.Configuration;
using SupervisaoAmbiental.Api.Interfaces;
using SupervisaoAmbiental.Api.Middleware;
using SupervisaoAmbiental.Api.Services;

var builder = WebApplication.CreateBuilder(args);

// Configuração de Controllers com tratamento padrão de validação
builder.Services.AddControllers()
    .ConfigureApiBehaviorOptions(options =>
    {
        options.SuppressModelStateInvalidFilter = false;
    });

// Configuração do Swagger/OpenAPI
builder.Services.AddEndpointsApiExplorer();
builder.Services.AddSwaggerGen(options =>
{
    options.SwaggerDoc("v1", new OpenApiInfo
    {
        Title = "SupervisaoAmbiental API",
        Version = "v1",
        Description = "API REST back-end em ASP.NET Core para sistema de monitoramento ambiental IoT com ESP32 e FIWARE.\n\n" +
                      "- Integração em tempo real com Orion Context Broker (NGSI-v2)\n" +
                      "- Histórico de medições (temperatura, umidade, luminosidade) via STH-Comet\n" +
                      "- Envio de comandos aos atuadores do ESP32\n" +
                      "- Persistência delegada integralmente ao ecossistema FIWARE",
        Contact = new OpenApiContact
        {
            Name = "Equipe N2 — Engenharia da Computação"
        }
    });

    var xmlFile = $"{Assembly.GetExecutingAssembly().GetName().Name}.xml";
    var xmlPath = Path.Combine(AppContext.BaseDirectory, xmlFile);
    if (File.Exists(xmlPath))
    {
        options.IncludeXmlComments(xmlPath);
    }
});

// Configurações do FIWARE mapeadas do appsettings.json
builder.Services.Configure<FiwareSettings>(
    builder.Configuration.GetSection(FiwareSettings.SectionName));

// Monitoramento automatico: medias recentes x limites definidos pela equipe.
builder.Services.AddOptions<MonitoramentoAutomaticoSettings>()
    .Bind(builder.Configuration.GetSection(MonitoramentoAutomaticoSettings.SectionName))
    .Validate(settings => settings.SaoValidas(),
        "Parametros invalidos em MonitoramentoAutomatico: verifique intervalos, amostras e limites.")
    .ValidateOnStart();

// Configuração do HttpClient nomeado para o Orion Context Broker
builder.Services.AddHttpClient("OrionClient", (sp, client) =>
{
    var settings = sp.GetRequiredService<IOptions<FiwareSettings>>().Value;

    if (Uri.TryCreate(settings.OrionBaseUrl, UriKind.Absolute, out var orionUri))
    {
        client.BaseAddress = orionUri;
    }

    client.Timeout = TimeSpan.FromSeconds(settings.TimeoutSeconds);
    client.DefaultRequestHeaders.Add("Fiware-Service", settings.Service);
    client.DefaultRequestHeaders.Add("Fiware-Servicepath", settings.ServicePath);
});

// Configuração do HttpClient nomeado para o STH-Comet
builder.Services.AddHttpClient("SthCometClient", (sp, client) =>
{
    var settings = sp.GetRequiredService<IOptions<FiwareSettings>>().Value;

    if (Uri.TryCreate(settings.SthCometBaseUrl, UriKind.Absolute, out var sthUri))
    {
        client.BaseAddress = sthUri;
    }

    client.Timeout = TimeSpan.FromSeconds(settings.TimeoutSeconds);
    client.DefaultRequestHeaders.Add("Fiware-Service", settings.Service);
    client.DefaultRequestHeaders.Add("Fiware-Servicepath", settings.ServicePath);
});

// Registro dos serviços de domínio
builder.Services.AddScoped<IOrionService, OrionService>();
builder.Services.AddScoped<ISthCometService, SthCometService>();

// O mesmo coordenador e compartilhado entre comandos manuais e automaticos.
builder.Services.AddSingleton<ConfiguracaoMonitoramentoStore>();
builder.Services.AddSingleton<ControleDeAlertas>();
builder.Services.AddScoped<MonitoramentoAutomaticoExecutor>();
builder.Services.AddHostedService<MonitoramentoAutomaticoBackgroundService>();

// Configuração de CORS para permitir integração com o Front-end
builder.Services.AddCors(options =>
{
    options.AddPolicy("FrontendPolicy", policy =>
    {
        var configuredOrigins = builder.Configuration
            .GetSection("Cors:AllowedOrigins")
            .Get<string[]>();

        var origins = (configuredOrigins != null && configuredOrigins.Length > 0)
            ? configuredOrigins
            : new[] { "http://localhost:3000", "http://localhost:5500", "http://127.0.0.1:5500" };

        policy.WithOrigins(origins)
              .AllowAnyMethod()
              .AllowAnyHeader();
    });
});

// Suporte a ProblemDetails
builder.Services.AddProblemDetails();

var app = builder.Build();

// Middleware de tratamento global de exceções
app.UseMiddleware<GlobalExceptionMiddleware>();

// Habilitar Swagger em ambiente de desenvolvimento
if (app.Environment.IsDevelopment())
{
    app.UseSwagger();
    app.UseSwaggerUI(c =>
    {
        c.SwaggerEndpoint("/swagger/v1/swagger.json", "SupervisaoAmbiental API v1");
        c.RoutePrefix = "swagger";
    });
}

// Serve o front-end estático (pasta wwwroot) na raiz: http://localhost:5000/
app.UseDefaultFiles();
app.UseStaticFiles();

app.UseHttpsRedirection();

// Habilitar política de CORS
app.UseCors("FrontendPolicy");

app.UseAuthorization();

app.MapControllers();

app.Run();

// Tornar a classe Program acessível para projetos de testes de integração, se necessário
public partial class Program { }
