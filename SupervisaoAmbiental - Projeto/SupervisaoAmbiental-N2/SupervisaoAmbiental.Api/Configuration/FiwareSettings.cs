namespace SupervisaoAmbiental.Api.Configuration
{
    /// <summary>
    /// Configurações centralizadas para comunicação com a infraestrutura FIWARE.
    /// </summary>
    public class FiwareSettings
    {
        public const string SectionName = "Fiware";

        /// <summary>
        /// URL base do Orion Context Broker (ex: http://IP_DA_SUA_VM:1026).
        /// </summary>
        public string OrionBaseUrl { get; set; } = string.Empty;

        /// <summary>
        /// URL base do STH-Comet (ex: http://IP_DA_SUA_VM:8666).
        /// </summary>
        public string SthCometBaseUrl { get; set; } = string.Empty;

        /// <summary>
        /// Header Fiware-Service. Padrão: environment.
        /// </summary>
        public string Service { get; set; } = "environment";

        /// <summary>
        /// Header Fiware-Servicepath. Padrão: /.
        /// </summary>
        public string ServicePath { get; set; } = "/";

        /// <summary>
        /// Tipo de entidade monitorada. Padrão: EnvMonitor.
        /// </summary>
        public string EntityType { get; set; } = "EnvMonitor";

        /// <summary>
        /// ID da entidade física principal protegida contra exclusão.
        /// </summary>
        public string MainEntityId { get; set; } = "urn:ngsi-ld:EnvMonitor:001";

        /// <summary>
        /// Timeout em segundos para requisições HTTP ao FIWARE.
        /// </summary>
        public int TimeoutSeconds { get; set; } = 30;
    }
}
