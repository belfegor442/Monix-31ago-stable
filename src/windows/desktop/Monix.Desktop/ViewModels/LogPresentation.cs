using System.Text.RegularExpressions;
using System.Windows.Media;

namespace Monix.Desktop.ViewModels;

public static class LogPresentation
{
    private static readonly Regex MetadataPattern = new(
        @"\[(?<key>[A-Z][A-Z0-9_]*)=(?<value>[^\]]*)\]\s*",
        RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex RepeatedWhitespace = new(@"\s{2,}", RegexOptions.Compiled);

    private static readonly Brush InfoBrush = CreateBrush(0x80, 0xBA, 0x73);
    private static readonly Brush NoticeBrush = CreateBrush(0x75, 0xC4, 0xD6);
    private static readonly Brush WarningBrush = CreateBrush(0xF0, 0xC1, 0x63);
    private static readonly Brush ErrorBrush = CreateBrush(0xE5, 0x72, 0x72);
    private static readonly Brush CriticalBrush = CreateBrush(0xFF, 0x4C, 0x4C);
    private static readonly Brush FileBrush = CreateBrush(0x78, 0xBD, 0xD3);
    private static readonly Brush NetworkBrush = CreateBrush(0x7F, 0xA9, 0xE8);
    private static readonly Brush ProcessBrush = CreateBrush(0xB9, 0x9A, 0xE7);
    private static readonly Brush WindowsBrush = CreateBrush(0xD2, 0xA4, 0x70);
    private static readonly Brush HardwareBrush = CreateBrush(0x8D, 0xC8, 0x9F);
    private static readonly Brush SettingsBrush = CreateBrush(0xC7, 0xB9, 0x79);
    private static readonly Brush SecurityBrush = CreateBrush(0xD7, 0x9A, 0x67);
    private static readonly Brush DeviceBrush = CreateBrush(0x9B, 0xC7, 0xB2);
    private static readonly Brush StorageBrush = CreateBrush(0xB8, 0xA1, 0x79);

    public static string AreaTag(string source, string message)
    {
        var category = GetField(message, "CATEGORY");
        var identity = $"{category} {source}".ToUpperInvariant();

        if (identity.Contains("SECURITY") || identity.Contains("DEFENDER") ||
            identity.Contains("FIREWALL") || identity.Contains("ACCOUNTS"))
            return "SEGURIDAD";
        if (identity.Contains("DEVICES") || identity.Contains("BLUETOOTH") ||
            identity.Contains("USB") || identity.Contains("PNP"))
            return "DISPOSITIVOS";
        if (identity.Contains("BACKUP") || identity.Contains("RECOVERY") ||
            identity.Contains("STORAGE") || identity.Contains("VOLUMES"))
            return "ALMACENAMIENTO";
        if (identity.Contains("VIRTUALIZATION") || identity.Contains("SYNC"))
            return "SISTEMA";
        if (identity.Contains("REGISTRY") || identity.Contains("SERVICES") ||
            identity.Contains("TASKS") || identity.Contains("SCRIPTS") ||
            identity.Contains("SOFTWARE") || identity.Contains("DRIVERS"))
            return "WINDOWS";

        if (identity.Contains("FILE") || identity.Contains("STORAGE") || identity.Contains("DISK") ||
            identity.Contains("FILESYS"))
            return "ARCHIVOS";
        if (identity.Contains("NETWORK") || identity.Contains("TCP") || identity.Contains("UDP") ||
            identity.Contains("NET"))
            return "RED";
        if (identity.Contains("PROCESS") || identity.Contains("PROCESO"))
            return "PROCESOS";
        if (identity.Contains("HARDWARE") || identity.Contains("SENSOR") || identity.Contains("GPU") ||
            identity.Contains("CPU") || identity.Contains("VOLTAGE") || identity.Contains("THERMAL"))
            return "HARDWARE";
        if (identity.Contains("KERNEL") || identity.Contains("WINDOWS") || identity.Contains("DRIVER") ||
            identity.Contains("SERVICES") || identity.Contains("UPDATES") || identity.Contains("EVENTLOG"))
            return "WINDOWS";
        if (identity.Contains("TELEMETRY"))
            return "SISTEMA";
        if (identity.Contains("SETTING") || identity.Contains("STARTUP"))
            return "AJUSTES";
        return "MONIX";
    }

    public static string AreaName(string source, string message) => AreaTag(source, message) switch
    {
        "ARCHIVOS" => "Archivos",
        "RED" => "Red",
        "PROCESOS" => "Procesos",
        "HARDWARE" => "Hardware",
        "WINDOWS" => "Windows",
        "SISTEMA" => "Sistema",
        "AJUSTES" => "Configuración",
        "SEGURIDAD" => "Seguridad",
        "DISPOSITIVOS" => "Dispositivos",
        "ALMACENAMIENTO" => "Almacenamiento",
        _ => "Monix"
    };

    public static Brush AreaBrush(string source, string message) => AreaTag(source, message) switch
    {
        "ARCHIVOS" => FileBrush,
        "RED" => NetworkBrush,
        "PROCESOS" => ProcessBrush,
        "WINDOWS" => WindowsBrush,
        "HARDWARE" => HardwareBrush,
        "AJUSTES" => SettingsBrush,
        "SEGURIDAD" => SecurityBrush,
        "DISPOSITIVOS" => DeviceBrush,
        "ALMACENAMIENTO" => StorageBrush,
        _ => InfoBrush
    };

    public static string SourceName(string source, string message)
    {
        var captureSource = GetField(message, "SOURCE");
        var value = string.IsNullOrWhiteSpace(captureSource) ? source : captureSource;
        var normalized = value.ToUpperInvariant();

        if (normalized.Contains("USN JOURNAL") || normalized.Contains("FSCTL_READ_USN_JOURNAL") ||
            normalized.Contains("FILESYSTEMWATCHER") || normalized.Contains("READDIRECTORYCHANGES") ||
            normalized.Contains("FILESYS"))
            return "Monitor de archivos";
        if (normalized.Contains("IP HELPER") || normalized.Contains("TCP_TABLE") ||
            normalized.Contains("UDP_TABLE") || normalized.Contains("NETWORK"))
            return "Monitor de red";
        if (normalized.Contains("WINVERIFYTRUST") || normalized.Contains("SHA-256"))
            return "Seguridad de archivos";
        if (normalized.Contains("MICROSOFT-WINDOWS-KERNEL-PROCESS") || normalized.Contains("ETW") ||
            normalized.Contains("WMI PROCESS TRACE") || normalized.Contains("WIN32_PROCESS") ||
            normalized.Contains("PROCESS SNAPSHOT") || normalized.Contains("PROCESS API") ||
            normalized.Contains("PROCESS EXPLORER") || normalized.Contains("PROCESS"))
            return "Monitor de procesos";
        if (normalized.Contains("WINDOWS EVENT LOG"))
            return "Registro de Windows";
        if (normalized.Contains("REGISTRY") || normalized.Contains("SETTINGS"))
            return "Configuración de Windows";
        if (normalized.Contains("NETWORKINTERFACE"))
            return "Configuración de red";
        if (normalized.Contains("LIBREHARDWAREMONITOR") || normalized.Contains("LHM") ||
            normalized.Contains("HARDWARE"))
            return "Sensores del equipo";
        if (normalized.Contains("TELEMETRY"))
            return "Estado del sistema";
        if (normalized.Contains("MONIX DETECTION"))
            return "Supervisión de Monix";
        if (normalized.Contains("MONIXLOGSTORE"))
            return "Registro de actividad";
        if (normalized.Contains("MONIX.DESKTOP"))
            return "Aplicación Monix";

        return "Origen del sistema";
    }
    public static string EventName(string id, string message)
    {
        var key = id.ToUpperInvariant();
        var state = GetField(message, "STATE");

        return key switch
        {
            "FILE-CREATE" => "Archivo creado",
            "FILE-CHANGE" => "Archivo modificado",
            "FILE-DELETE" => "Archivo eliminado",
            "FILE-RENAME" => "Archivo renombrado",
            "FILE-INTEGRITY" => "Comprobación de firma digital",
            "FILE-INTEGRITY-IO" => "No se pudo leer un archivo",
            "FILE-INTEGRITY-ACCESS" => "Acceso a archivo denegado",
            "FILE-INTEGRITY-CRYPTO" => "Error al verificar una firma",
            "FILESYS-READY" => "Vigilancia de archivos iniciada",
            "FILESYS-CAPTURE-GAP" => "Interrupción en la vigilancia de archivos",
            "FILESYS-CAPTURE-RESTORED" => "Vigilancia de archivos restablecida",
            "FILESYS-CAPTURE-RECOVERY-FAILED" => "No se pudo restablecer la vigilancia de archivos",
            "USN-FILE_CREATED" => "Archivo creado",
            "USN-FILE_DELETED" => "Archivo eliminado",
            "USN-RENAME_OLD_NAME" => "Archivo renombrado",
            "USN-RENAME_NEW_NAME" => "Archivo renombrado",
            "USN-FILE_DATA_CHANGED" => "Contenido de archivo modificado",
            "USN-SECURITY_CHANGED" => "Permisos de archivo modificados",
            "USN-BASIC_INFO_CHANGED" => "Propiedades de archivo modificadas",
            "USN-REPARSE_POINT_CHANGED" => "Acceso al archivo modificado",
            "USN-HARD_LINK_CHANGED" => "Vínculos de archivo modificados",
            "USN-FILE_METADATA_CHANGED" => "Propiedades de archivo modificadas",
            "NET-TCP-OPEN" when state == "TIME-WAIT" => "Conexión de red finalizando",
            "NET-TCP-OPEN" when state == "LISTEN" => "Aplicación esperando conexiones",
            "NET-TCP-OPEN" => "Actividad de red detectada",
            "NET-TCP-BASELINE" => "Actividad de red ya existente",
            "NET-TCP-TIME-WAIT" => "Conexión de red finalizando",
            "NET-UDP-BASELINE" => "Actividad de red ya existente",
            "NET-UDP-BASELINE-SUMMARY" => "Resumen de actividad de red",
            "NET-UDP-RANGE-SUMMARY" when GetField(message, "ACTION") == "RELEASED" => "Finalización agrupada de actividad de red",
            "NET-UDP-RANGE-SUMMARY" => "Inicio agrupado de actividad de red",
            "NET-TCP-STATE" when GetField(message, "NEW_STATE") == "TIME-WAIT" => "Conexión de red finalizando",
            "NET-TCP-STATE" => "Estado de conexión actualizado",
            "NET-TCP-CLOSED" => "Actividad de red finalizada",
            "NET-UDP-OPEN" => "Actividad de red local detectada",
            "NET-UDP-CLOSED" => "Actividad de red local finalizada",
            "NET-BASELINE" => "Inventario inicial de red",
            "NET-IPHELPER-ERROR" or "NET-IPHELPER-MISSING" => "Error en la captura de red",
            "PROC-TRACE-READY" => "Seguimiento de procesos iniciado",
            "PROC-ETW-READY" => "Supervisión de procesos iniciada",
            "PROC-ETW-UNAVAILABLE" => "Supervisión avanzada de procesos no disponible",
            "PROC-ETW-STOPPED" => "Supervisión de procesos interrumpida",
            "PROC-ETW-FALLBACK" => "Cambio al método alternativo de supervisión de procesos",
            "PROC-WMI-READY" => "Método alternativo de supervisión de procesos iniciado",
            "PROC-SNAPSHOT-READY" => "Inventario alternativo de procesos iniciado",
            "PROC-SNAPSHOT-PARENT-UNAVAILABLE" => "Atribución de proceso de origen no disponible",
            "PROC-STOP-TRACE" => "Seguimiento de cierres no disponible",
            "PROC-WMI-UNAVAILABLE" => "Seguimiento avanzado de procesos no disponible",
            "PROC-FALLBACK-FAILED" => "Error en el inventario de procesos",
            "PROC-INSPECT" => "Inspección de proceso",
            "OS-KERNEL-READY" => "Registro de Windows conectado",
            "OS-EVENTLOG-GAP" => "Posible pérdida de eventos de Windows",
            "OS-EVENTLOG-RESET" => "Registro de Windows reiniciado",
            "OS-EVENTLOG-EMPTY" => "Sin respuesta del registro de Windows",
            "OS-EVENTLOG-READ" => "Error al leer eventos de Windows",
            "OS-EVENTLOG-RESTORED" => "Lectura de eventos recuperada",
            "DETECTOR-REGISTRY" => "Detectores registrados",
            "DETECTOR-START" => "Error al iniciar los detectores",
            "BOOT" => "Inicio de Monix",
            "LHM" => "Proveedor de sensores",
            "HEARTBEAT" => "Resumen periódico del sistema",
            "SENSORS" => "Lecturas de sensores actualizadas",
            "STARTUP" => "Configuración de inicio",
            "PROCESS-PRIORITY" => "Prioridad de proceso modificada",
            "PROCESS-KILL" => "Finalización de proceso",
            "PROCESS-CLOSE" => "Cierre de proceso solicitado",
            _ when key.StartsWith("PROC-START-", StringComparison.Ordinal) => "Inicio de proceso supervisado",
            _ when key.StartsWith("PROC-INSPECT-", StringComparison.Ordinal) => "Inspección de proceso",
            _ when key.StartsWith("PROC-ETW-LOSS-", StringComparison.Ordinal) => "Pérdida de observaciones de proceso",
            _ when key.StartsWith("OS-SYSTEM-", StringComparison.Ordinal) => "Evento del sistema",
            _ when key.StartsWith("OS-APPLICATION-", StringComparison.Ordinal) => "Evento de aplicación",
            _ when key.StartsWith("FILESYS-USN-GAP-", StringComparison.Ordinal) => "Interrupción en la vigilancia de archivos",
            _ when key.StartsWith("FILESYS-USN-", StringComparison.Ordinal) => "Estado de la vigilancia de archivos",
            _ => FriendlyDetectionEventName(key)
        };
    }

    private static string FriendlyDetectionEventName(string key) => key switch
    {
        "SECURITY-LOGON-SUCCESS" => "Inicio de sesión correcto",
        "SECURITY-LOGON-FAILED" => "Inicio de sesión fallido",
        "SECURITY-LOGOFF" => "Cierre de sesión",
        "SECURITY-EXPLICIT-CREDENTIALS" => "Uso de credenciales explícitas",
        "SECURITY-SPECIAL-PRIVILEGES" => "Asignación de privilegios especiales",
        "SECURITY-ACCOUNT-CREATED" => "Cuenta de usuario creada",
        "SECURITY-ACCOUNT-ENABLED" => "Cuenta de usuario habilitada",
        "SECURITY-ACCOUNT-DISABLED" => "Cuenta de usuario deshabilitada",
        "SECURITY-ACCOUNT-DELETED" => "Cuenta de usuario eliminada",
        "SECURITY-GROUP-MEMBER-ADDED" => "Usuario añadido a un grupo",
        "SECURITY-GROUP-MEMBER-REMOVED" => "Usuario retirado de un grupo",
        "SECURITY-ACCOUNT-LOCKED" => "Cuenta bloqueada",
        "SECURITY-AUDIT-CLEARED" => "Registro de auditoría borrado",
        "TASK-REGISTERED" => "Tarea programada creada",
        "TASK-UPDATED" => "Tarea programada modificada",
        "TASK-DELETED" => "Tarea programada eliminada",
        "TASK-COMPLETED" => "Tarea programada completada",
        "TASK-ACTION-STARTED" => "Acción de tarea iniciada",
        "TASK-ACTION-COMPLETED" => "Acción de tarea finalizada",
        "TASK-ACTION-FAILED" => "Acción de tarea no iniciada",
        "SERVICE-START-FAILED" => "Servicio no pudo iniciarse",
        "SERVICE-UNEXPECTED-STOP" => "Servicio se detuvo inesperadamente",
        "SERVICE-STATE-CHANGED" => "Estado de servicio modificado",
        "SERVICE-START-TYPE-CHANGED" => "Configuración de inicio de servicio modificada",
        "SERVICE-INSTALLED" => "Servicio nuevo instalado",
        "DRIVER-DEVICE-EVENT" => "Evento de controlador o dispositivo",
        "DEFENDER-THREAT-DETECTED" => "Microsoft Defender informó de una amenaza",
        "DEFENDER-ACTION-TAKEN" => "Microsoft Defender aplicó una acción",
        "DEFENDER-ACTION-FAILED" => "Microsoft Defender no pudo completar una acción",
        "DEFENDER-ATTACK-SURFACE-BLOCK" => "Protección bloqueó una acción",
        "DEFENDER-ATTACK-SURFACE-AUDIT" => "Protección registró una acción",
        "DEFENDER-REALTIME-DISABLED" => "Protección en tiempo real deshabilitada",
        "DEFENDER-PROTECTION-CHANGED" or "DEFENDER-CONFIGURATION-CHANGED" => "Configuración de Microsoft Defender modificada",
        "CODE-INTEGRITY-SIGNATURE-EVENT" or "CODE-INTEGRITY-VALIDATION" => "Comprobación de integridad de código",
        "CODE-INTEGRITY-AUDIT-BLOCK" => "La política habría bloqueado un archivo",
        "CODE-INTEGRITY-BLOCKED" => "La política bloqueó un archivo",
        "CODE-INTEGRITY-DIAGNOSTIC" => "Incidencia de integridad de código",
        "FIREWALL-RULE-ADDED" => "Regla de firewall añadida",
        "FIREWALL-RULE-CHANGED" => "Regla de firewall modificada",
        "FIREWALL-RULE-DELETED" => "Regla de firewall eliminada",
        "FIREWALL-POLICY-CHANGED" => "Política o perfil de firewall modificado",
        "FIREWALL-DIAGNOSTIC" => "Incidencia del firewall de Windows",
        "DEVICE-DRIVER-INSTALLED" => "Controlador de dispositivo instalado",
        "DEVICE-DRIVER-FAILED" => "Instalación de controlador fallida",
        "DEVICE-DRIVER-REMOVED" => "Controlador de dispositivo retirado",
        "DEVICE-CONNECTED" => "Dispositivo conectado o iniciado",
        "DEVICE-DISCONNECTED" => "Dispositivo desconectado o retirado",
        "DEVICE-SETUP-DIAGNOSTIC" => "Incidencia de instalación de dispositivo",
        "BLUETOOTH-DIAGNOSTIC" => "Incidencia de Bluetooth",
        "BLUETOOTH-DEVICE-EVENT" => "Actividad de dispositivo Bluetooth",
        "BLUETOOTH-PAIRED" => "Dispositivo Bluetooth emparejado",
        "BLUETOOTH-UNPAIRED" => "Dispositivo Bluetooth desvinculado",
        "BLUETOOTH-CONNECTED" => "Dispositivo Bluetooth conectado",
        "BLUETOOTH-DISCONNECTED" => "Dispositivo Bluetooth desconectado",
        "BACKUP-RECOVERY-DIAGNOSTIC" => "Incidencia de copia o recuperación",
        "BACKUP-RECOVERY-ACTIVITY" => "Actividad de copia o instantánea",
        "BACKUP-STARTED" => "Copia de seguridad iniciada",
        "BACKUP-COMPLETED" => "Copia de seguridad completada",
        "BACKUP-FAILED" => "Copia de seguridad fallida",
        "BACKUP-CANCELLED" => "Operación de copia cancelada",
        "BACKUP-RESTORE-POINT-CREATED" => "Punto de restauración creado",
        "BACKUP-RESTORE-POINT-DELETED" => "Punto de restauración eliminado",
        "BACKUP-SHADOW-COPY-DELETED" => "Instantánea de volumen eliminada",
        "BACKUP-MASS-DELETION" => "Eliminación concentrada en copias de seguridad",
        "DNS-NETWORK-DIAGNOSTIC" => "Incidencia de DNS o conectividad",
        "DNS-NETWORK-STATE" => "Cambio de estado o configuración de red",
        "REMOTE-RDP-AUTHENTICATED" => "Autenticación de escritorio remoto completada",
        "REMOTE-RDP-LOGON" => "Sesión de escritorio remoto iniciada",
        "REMOTE-RDP-SHELL-STARTED" => "Entorno de sesión remota iniciado",
        "REMOTE-RDP-LOGOFF" => "Sesión de escritorio remoto cerrada",
        "REMOTE-RDP-DISCONNECTED" => "Sesión de escritorio remoto desconectada",
        "REMOTE-RDP-RECONNECTED" => "Sesión de escritorio remoto reconectada",
        "REMOTE-RDP-SESSION-STATE" => "Estado de sesión remota modificado",
        "STORAGE-DIAGNOSTIC" => "Incidencia de almacenamiento o volumen",
        "STORAGE-STATE-CHANGE" => "Estado de dispositivo o volumen modificado",
        "SOFTWARE-DEPLOYMENT-FAILED" => "Incidencia de instalación o actualización",
        "SOFTWARE-INSTALLED" => "Aplicación instalada",
        "SOFTWARE-REMOVED" => "Aplicación desinstalada",
        "SOFTWARE-DEPLOYMENT-ACTIVITY" => "Actividad de despliegue de aplicación",
        "POWERSHELL-MODULE-LOG" => "Actividad de módulo PowerShell",
        "POWERSHELL-SCRIPTBLOCK" => "Bloque de script PowerShell registrado",
        "POWERSHELL-INVOCATION-START" => "Invocación de script PowerShell iniciada",
        "POWERSHELL-INVOCATION-END" => "Invocación de script PowerShell finalizada",
        "REGISTRY-BASELINE" => "Línea base de persistencia del registro",
        "REGISTRY-VALUE-CREATED" => "Valor de inicio automático creado",
        "REGISTRY-VALUE-MODIFIED" => "Valor de inicio automático modificado",
        "REGISTRY-VALUE-REMOVED" => "Valor de inicio automático eliminado",
        "REGISTRY-CAPTURE-ERROR" => "Error al supervisar el registro",
        "NETWORK-CONFIG-BASELINE" => "Línea base de configuración de red",
        "NETWORK-ADAPTER-ADDED" => "Adaptador de red detectado",
        "NETWORK-ADAPTER-REMOVED" => "Adaptador de red retirado",
        "NETWORK-CONFIG-CHANGED" => "Direcciones o configuración DNS modificadas",
        "NETWORK-ADAPTER-STATE" => "Estado de adaptador de red modificado",
        "NETWORK-CONFIG-CAPTURE-ERROR" => "Error al consultar la configuración de red",
        "VM-STARTED" => "Proceso de máquina virtual iniciado",
        "VM-STOPPED" => "Proceso de máquina virtual detenido",
        "SYNC-STARTED" => "Cliente de sincronización iniciado",
        "SYNC-STOPPED" => "Cliente de sincronización detenido",
        "RECOVERY-STARTED" => "Herramienta de recuperación iniciada",
        "RECOVERY-STOPPED" => "Herramienta de recuperación detenida",
        "EVENT-CHANNEL-CAPTURE-GAP" => "Posible pérdida de eventos de Windows",
        "EVENT-CLASSIFICATION-ERROR" => "Error al clasificar un evento de Windows",
        _ when key.StartsWith("MODULE-", StringComparison.Ordinal) && key.EndsWith("-ACTIVE", StringComparison.Ordinal) => "Detector activo",
        _ when key.StartsWith("MODULE-", StringComparison.Ordinal) && key.EndsWith("-DEGRADED", StringComparison.Ordinal) => "Detector con cobertura limitada",
        _ when key.StartsWith("MODULE-", StringComparison.Ordinal) && key.EndsWith("-UNAVAILABLE", StringComparison.Ordinal) => "Detector no disponible",
        _ when key.StartsWith("MODULE-", StringComparison.Ordinal) => "Estado de detector modificado",
        _ => "Actividad del sistema"
    };

    public static string SeverityTag(string level) => level.ToUpperInvariant() switch
    {
        "DEBUG" => "DEBUG",
        "NOTICE" => "AVISO",
        "WARNING" => "AVISO",
        "ERROR" => "ERROR",
        "CRITICAL" or "FATAL" => "CRÍTICO",
        _ => "INFO"
    };

    public static string SeverityName(string level) => level.ToUpperInvariant() switch
    {
        "DEBUG" => "Diagnóstico",
        "NOTICE" => "Aviso",
        "WARNING" => "Advertencia",
        "ERROR" => "Error",
        "CRITICAL" or "FATAL" => "Crítico",
        _ => "Información"
    };

    public static Brush SeverityBrush(string level) => level.ToUpperInvariant() switch
    {
        "DEBUG" => NoticeBrush,
        "NOTICE" => NoticeBrush,
        "WARNING" => WarningBrush,
        "ERROR" => ErrorBrush,
        "CRITICAL" or "FATAL" => CriticalBrush,
        _ => InfoBrush
    };

    public static string Summary(string source, string level, string id, string message)
    {
        var fields = ReadFields(message);
        var key = id.ToUpperInvariant();

        if (key.StartsWith("USN-", StringComparison.Ordinal))
        {
            var fileName = Get(fields, "FILE_NAME");
            var subject = fileName.Length == 0 ? "un archivo" : $"«{fileName}»";
            var action = key switch
            {
                "USN-FILE_CREATED" => $"Se creó {subject}.",
                "USN-FILE_DELETED" => $"Se eliminó {subject}.",
                "USN-RENAME_OLD_NAME" or "USN-RENAME_NEW_NAME" => $"Se modificó el nombre de {subject}.",
                "USN-FILE_DATA_CHANGED" => $"Se modificó el contenido de {subject}.",
                "USN-SECURITY_CHANGED" => $"Se modificaron los permisos de {subject}.",
                "USN-BASIC_INFO_CHANGED" => $"Se modificaron las propiedades de {subject}.",
                "USN-REPARSE_POINT_CHANGED" => $"Se modificó la forma en que Windows accede a {subject}.",
                "USN-HARD_LINK_CHANGED" => $"Se modificaron los vínculos de {subject}.",
                _ => $"Se registró un cambio en {subject}."
            };
            return action;
        }
        if (key is "FILE-CREATE" or "FILE-CHANGE" or "FILE-DELETE")
        {
            var action = key switch
            {
                "FILE-CREATE" => "Se creó",
                "FILE-DELETE" => "Se eliminó",
                _ => "Se modificó"
            };
            var file = DescribeFile(Get(fields, "PATH"));
            return file.Length == 0 ? $"{action} un archivo." : $"{action} {file}.";
        }

        if (key == "FILE-RENAME")
        {
            var oldName = DescribeFile(Get(fields, "OLD"));
            var newName = DescribeFile(Get(fields, "NEW"));
            return oldName.Length == 0 || newName.Length == 0
                ? "Se renombró un archivo."
                : $"Se renombró {oldName} a {newName}.";
        }

        if (key == "FILE-INTEGRITY")
        {
            var file = DescribeFile(Get(fields, "PATH"));
            var signature = Get(fields, "AUTHENTICODE");
            if (signature.Equals("VALID", StringComparison.OrdinalIgnoreCase))
                return $"La firma digital de {file} es válida.";
            if (signature.Contains("UNVERIFIED", StringComparison.OrdinalIgnoreCase))
                return $"No se pudo confirmar la firma digital de {file}.";
            return $"La firma digital de {file} no se ha podido validar.";
        }

        if (key == "NET-TCP-OPEN" && Get(fields, "STATE") == "TIME-WAIT")
            return TcpDescription("Se detectó el cierre de una conexión de red", fields);
        if (key == "NET-TCP-TIME-WAIT")
            return TcpDescription("Finalizó una conexión de red", fields);
        if (key == "NET-TCP-OPEN" && Get(fields, "STATE") == "LISTEN")
        {
            var listeningProcess = FriendlyProcess(Get(fields, "PROCESS"));
            return listeningProcess.Length == 0
                ? "Se detectó una aplicación esperando conexiones."
                : $"Se detectó que {listeningProcess} está esperando conexiones.";
        }
        if (key == "NET-TCP-OPEN")
            return TcpDescription("Se detectó actividad de red", fields);
        if (key == "NET-TCP-STATE")
        {
            var ownerWasPreviouslyObserved = Get(fields, "OWNER") == "LAST_OBSERVED";
            var process = FriendlyProcess(
                ownerWasPreviouslyObserved ? Get(fields, "LAST_PROCESS") : Get(fields, "PROCESS"));
            if (ownerWasPreviouslyObserved)
                return process.Length == 0
                    ? "Se detectó el cierre de una conexión anteriormente activa."
                    : $"Se detectó el cierre de una conexión que anteriormente estaba asociada a {process}.";
            return process.Length == 0
                ? "Se actualizó el estado de una conexión de red."
                : $"Se actualizó el estado de una conexión relacionada con {process}.";
        }
        if (key == "NET-TCP-CLOSED")
            return TcpDescription("Finalizó una conexión de red", fields);
        if (key == "NET-UDP-RANGE-SUMMARY" || key == "NET-UDP-BASELINE-SUMMARY")
        {
            var action = Get(fields, "ACTION") switch
            {
                "OPENED" => "inició",
                "RELEASED" => "finalizó",
                _ => "ya tenía activa"
            };
            var count = Get(fields, "COUNT");
            var process = FriendlyProcess(Get(fields, "PROCESS"));
            var quantity = int.TryParse(count, out var parsedCount) && parsedCount == 1
                ? "una comunicación local"
                : $"{(count.Length == 0 ? "varias" : count)} comunicaciones locales";
            return process.Length == 0
                ? $"Se detectó que {quantity} {action}."
                : $"{process} {action} {quantity}.";
        }
        if (key == "BACKUP-MASS-DELETION")
        {
            var count = Get(fields, "DELETED_FILES");
            var root = Get(fields, "ROOT");
            return $"Se detectó la eliminación de {count} archivos en la carpeta de copias {DescribeFolder(root)}.";
        }

        if (key == "NETWORK-CONFIG-BASELINE")
            return $"Se estableció la línea base de configuración para {Get(fields, "ADAPTERS")} adaptadores de red.";
        if (key is "NETWORK-ADAPTER-ADDED" or "NETWORK-ADAPTER-REMOVED" or
            "NETWORK-ADAPTER-STATE" or "NETWORK-CONFIG-CHANGED")
        {
            var name = Get(fields, "NAME");
            if (name.Length == 0)
                name = "un adaptador sin nombre";
            var operation = Get(fields, "OPERATION");
            if (key == "NETWORK-ADAPTER-ADDED" || operation == "ADDED")
                return $"Se detectó un nuevo adaptador de red: {name} ({Get(fields, "TYPE")}).";
            if (key == "NETWORK-ADAPTER-REMOVED" || operation == "REMOVED")
                return $"Se retiró o dejó de estar disponible el adaptador de red {name}.";
            if (key == "NETWORK-ADAPTER-STATE")
                return $"El estado del adaptador {name} cambió de {Get(fields, "PREVIOUS_STATUS")} a {Get(fields, "STATUS")}.";
            var dnsChanged = !string.Equals(Get(fields, "PREVIOUS_DNS_SERVERS"), Get(fields, "DNS_SERVERS"), StringComparison.Ordinal);
            var addressChanged = !string.Equals(Get(fields, "PREVIOUS_IP_ADDRESSES"), Get(fields, "IP_ADDRESSES"), StringComparison.Ordinal);
            var gatewayChanged = !string.Equals(Get(fields, "PREVIOUS_GATEWAYS"), Get(fields, "GATEWAYS"), StringComparison.Ordinal);
            var changed = new List<string>();
            if (addressChanged) changed.Add("direcciones IP");
            if (gatewayChanged) changed.Add("puertas de enlace");
            if (dnsChanged) changed.Add("servidores DNS");
            if (!string.Equals(Get(fields, "PREVIOUS_DHCP"), Get(fields, "DHCP"), StringComparison.Ordinal)) changed.Add("DHCP");
            if (!string.Equals(Get(fields, "PREVIOUS_DNS_SUFFIX"), Get(fields, "DNS_SUFFIX"), StringComparison.Ordinal)) changed.Add("sufijo DNS");
            return changed.Count == 0
                ? $"Se modificó la configuración del adaptador {name}."
                : $"Cambió {string.Join(", ", changed)} del adaptador {name}.";
        }

        if (key == "NET-UDP-OPEN")
        {
            var process = FriendlyProcess(Get(fields, "PROCESS"));
            return process.Length == 0
                ? "Se detectó actividad de red local."
                : $"Se detectó actividad de red local de {process}.";
        }
        if (key == "NET-UDP-CLOSED")
            return "Finalizó una actividad de red local.";
        if (key.StartsWith("PROC-START-", StringComparison.Ordinal))
        {
            var process = Get(fields, "process");
            var reason = Get(fields, "reason");
            if (reason.Contains("nombre de componente Windows", StringComparison.OrdinalIgnoreCase))
                return $"El proceso {process} utiliza el nombre de un componente de Windows desde una ubicación no habitual.";
            if (reason.Contains("ubicación temporal", StringComparison.OrdinalIgnoreCase))
                return $"El proceso {process} se inició desde una ubicación poco habitual.";
            if (Get(fields, "restartWindow").Length > 0)
                return $"El proceso {process} ha iniciado repetidamente en un intervalo corto.";
            var origin = Get(fields, "origin");
            return origin.Length > 0
                ? $"Se inició el proceso {process} desde un {origin}."
                : $"Se detectó el inicio del proceso {process}.";
        }

        if (fields.Count > 0)
        {
            var readableNarrative = StripMetadata(message);
            return readableNarrative.Length > 0 ? readableNarrative : FriendlyMetadataSummary(id, fields);
        }

        var clean = StripMetadata(message);
        if (clean.Length > 0 && IsDisplaySafe(clean))
            return clean;

        return key switch
        {
            "FILESYS-READY" => "La vigilancia de archivos está activa.",
            "FILESYS-CAPTURE-GAP" => "El monitor de archivos ha perdido continuidad de captura.",
            "NET-BASELINE" => "Se ha completado la revisión inicial de la actividad de red.",
            "PROC-TRACE-READY" => "La supervisión de procesos está activa.",
            "OS-KERNEL-READY" => "La lectura de eventos de Windows está activa.",
            _ => EventName(id, message) + "."
        };
    }

    private static string FriendlyMetadataSummary(string id, IReadOnlyDictionary<string, string> fields)
    {
        var eventName = EventName(id, string.Empty);
        var process = FriendlyProcess(Get(fields, "PROCESS"));
        if (process.Length > 0)
            return $"{eventName}: {process}.";

        var file = Get(fields, "FILE_NAME");
        if (file.Length == 0)
            file = Get(fields, "PATH");
        if (file.Length > 0)
            return $"{eventName}: {DescribeFile(file)}.";

        var name = Get(fields, "NAME");
        if (name.Length > 0 && IsDisplaySafe(name))
            return $"{eventName}: {name}.";

        var actor = Get(fields, "ACTOR");
        if (actor.Length > 0 && IsDisplaySafe(actor))
            return $"{eventName}. Cuenta relacionada: {actor}.";

        return eventName + ".";
    }
    public static string Details(string source, string level, string id, string message)
    {
        var fields = ReadFields(message);
        var lines = new List<string> { "Resumen: " + Summary(source, level, id, message) };
        var emittedLabels = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

        foreach (var pair in fields)
        {
            var label = DetailLabel(pair.Key);
            if (label.Length == 0 || !emittedLabels.Add(label))
                continue;

            var value = FriendlyFieldValue(pair.Key, pair.Value);
            if (value.Length > 0)
                lines.Add($"{label}: {value}");
        }

        if (lines.Count == 1)
            lines.Add("No hay más información legible disponible.");

        return string.Join(Environment.NewLine, lines);
    }
    public static string BuildReadableExport(
        IReadOnlyList<LogRow> rows,
        DateTime exportTime)
    {
        var builder = new System.Text.StringBuilder();
        builder.AppendLine("MONIX — REGISTRO DE ACTIVIDAD");
        builder.AppendLine($"Exportado: {exportTime:dd/MM/yyyy HH:mm:ss}");
        builder.AppendLine($"Entradas: {rows.Count:N0}");
        builder.AppendLine(new string('—', 72));

        foreach (var row in rows)
        {
            builder.AppendLine($"Hora: {row.Time}");
            builder.AppendLine($"Área: {row.AreaName}");
            builder.AppendLine($"Evento: {row.EventName}");
            builder.AppendLine($"Severidad: {row.SeverityName}");
            builder.AppendLine($"Origen: {row.SourceName}");
            builder.AppendLine($"Descripción: {row.MessageDisplayText}");
            builder.AppendLine("Detalles:");
            builder.AppendLine(row.DetailsDisplayText);
            builder.AppendLine(new string('—', 72));
        }

        return builder.ToString();
    }

    private static string TcpDescription(string prefix, IReadOnlyDictionary<string, string> fields)
    {
        var process = FriendlyProcess(Get(fields, "PROCESS"));
        return process.Length == 0
            ? $"{prefix}."
            : $"{prefix} asociada a {process}.";
    }

    private static string FriendlyProcess(string value)
    {
        if (string.IsNullOrWhiteSpace(value) ||
            value.Equals("Unknown", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("System", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("AccessDenied", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("N/D", StringComparison.OrdinalIgnoreCase))
            return string.Empty;

        var normalized = value.Trim().Trim('"');
        var separator = Math.Max(normalized.LastIndexOf('\\'), normalized.LastIndexOf('/'));
        return separator >= 0 ? normalized[(separator + 1)..] : normalized;
    }

    private static string FriendlyState(string value) => value.ToUpperInvariant() switch
    {
        "ESTABLISHED" or "ACTIVE" or "UP" => "Activo",
        "LISTEN" => "Esperando conexiones",
        "TIME-WAIT" or "FIN-WAIT-1" or "FIN-WAIT-2" or "CLOSE-WAIT" or "CLOSING" or "LAST-ACK" => "Cerrándose",
        "SYN-SENT" or "SYN-RECEIVED" => "Estableciendo conexión",
        "DELETE-TCB" or "CLOSED" or "DOWN" => "Cerrado o desconectado",
        "DEGRADED" => "Funcionamiento limitado",
        "UNAVAILABLE" => "No disponible",
        "STARTING" => "Iniciando",
        "STOPPED" => "Detenido",
        "ENABLED" => "Activado",
        "DISABLED" => "Desactivado",
        _ => IsDisplaySafe(value) ? value : "Sin información legible"
    };
    private static string DescribeFile(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || path.Equals("N/D", StringComparison.OrdinalIgnoreCase))
            return "un archivo";

        var normalized = path.Trim().Trim('"');
        var fileName = normalized.Split('\\', '/').LastOrDefault() ?? normalized;
        var parent = normalized.TrimEnd('\\', '/').Split('\\', '/').SkipLast(1).LastOrDefault();
        return string.IsNullOrWhiteSpace(parent)
            ? $"«{fileName}»"
            : $"«{fileName}» en «{parent}»";
    }

    private static string DetailLabel(string key) => key.ToUpperInvariant() switch
    {
        "CONFIDENCE" => "Evaluación de Monix",
        "PATH" => "Elemento afectado",
        "VALUE_PATH" => "Elemento de inicio automático",
        "FILE_NAME" => "Archivo",
        "OLD" => "Nombre anterior",
        "NEW" => "Nombre nuevo",
        "EXTENSION" => "Tipo de archivo",
        "ACTOR" => "Cuenta relacionada",
        "PROCESS" or "process" => "Aplicación relacionada",
        "PARENT" or "parent" => "Aplicación de origen",
        "ORIGIN" or "origin" => "Ubicación de inicio",
        "OPERATION" or "ACTION" => "Acción",
        "NAME" => "Elemento",
        "DESCRIPTION" => "Descripción",
        "TYPE" => "Tipo",
        "STATUS" => "Estado actual",
        "PREVIOUS_STATUS" => "Estado anterior",
        "STATE" => "Estado",
        "OLD_STATE" => "Estado anterior",
        "NEW_STATE" => "Estado actual",
        "COUNT" => "Cantidad detectada",
        "DELETED_FILES" => "Archivos afectados",
        "ROOT" => "Carpeta afectada",
        "AUTHENTICODE" => "Estado de la firma digital",
        "PUBLISHER" => "Editor del archivo",
        "ADAPTERS" => "Adaptadores detectados",
        _ => string.Empty
    };

    private static string FriendlyFieldValue(string key, string value)
    {
        if (string.IsNullOrWhiteSpace(value) || value.Equals("N/D", StringComparison.OrdinalIgnoreCase))
            return string.Empty;

        var normalizedKey = key.ToUpperInvariant();
        if (normalizedKey is "PROCESS" or "PARENT")
            return FriendlyProcess(value);
        if (normalizedKey == "PATH")
            return DescribeFile(value);
        if (normalizedKey == "ROOT")
            return DescribeFolder(value);
        if (normalizedKey == "VALUE_PATH")
            return FriendlyRegistryPath(value);
        if (normalizedKey == "FILE_NAME")
            return "«" + value.Trim(' ', '"') + "»";
        if (normalizedKey == "ACTOR" &&
            (value.Equals("Unknown", StringComparison.OrdinalIgnoreCase) ||
             value.Equals("System", StringComparison.OrdinalIgnoreCase) ||
             value.Equals("AccessDenied", StringComparison.OrdinalIgnoreCase)))
            return string.Empty;

        return normalizedKey switch
        {
            "CONFIDENCE" => value.ToUpperInvariant() switch
            {
                "CONFIRMED" => "Observación directa. Por sí sola no indica actividad maliciosa.",
                "PROBABLE" => "Hay indicios, pero falta contexto para confirmarlos.",
                "SUSPICIOUS" => "Requiere revisión; todavía no demuestra una amenaza.",
                _ => "Evaluación no concluyente."
            },
            "OPERATION" => value.ToUpperInvariant() switch
            {
                "CREATE" => "Creación",
                "CHANGE" or "MODIFIED" or "CHANGED" => "Modificación",
                "DELETE" => "Eliminación",
                "RENAME" => "Cambio de nombre",
                "STARTED" => "Inicio",
                "STOPPED" => "Finalización",
                "ADDED" => "Añadido",
                "REMOVED" => "Retirado",
                _ => value
            },
            "ACTION" => value.ToUpperInvariant() switch
            {
                "OPENED" => "Inicio de actividad",
                "RELEASED" => "Fin de actividad",
                "EXISTING" => "Ya estaba presente al iniciar Monix",
                "STARTED" => "Inicio",
                "STOPPED" => "Finalización",
                "ADDED" => "Añadido",
                "REMOVED" => "Retirado",
                "CHANGED" => "Modificación",
                _ => value
            },
            "ORIGIN" => FriendlyOrigin(value),
            "TYPE" => FriendlyObjectType(value),
            "STATE" or "OLD_STATE" or "NEW_STATE" or "STATUS" or "PREVIOUS_STATUS" => FriendlyState(value),
            "AUTHENTICODE" => value.ToUpperInvariant() switch
            {
                "VALID" => "Correcta",
                "INVALID" => "No válida",
                _ when value.Contains("UNVERIFIED", StringComparison.OrdinalIgnoreCase) => "No se pudo confirmar",
                _ => "No confirmada"
            },
            "COUNT" or "DELETED_FILES" or "ADAPTERS" => value,
            "NAME" or "DESCRIPTION" or "PUBLISHER" => IsDisplaySafe(value) ? value : string.Empty,
            "EXTENSION" => value.StartsWith('.') ? value.ToUpperInvariant() : "." + value.ToUpperInvariant(),
            "ACTOR" => value,
            _ => string.Empty
        };
    }

    private static string DescribeFolder(string path)
    {
        if (string.IsNullOrWhiteSpace(path))
            return string.Empty;

        var normalized = path.Trim().Trim('"').TrimEnd('\\', '/');
        var folder = normalized.Split('\\', '/').LastOrDefault() ?? normalized;
        return IsDisplaySafe(folder) ? $"«{folder}»" : string.Empty;
    }

    private static string FriendlyRegistryPath(string path)
    {
        if (string.IsNullOrWhiteSpace(path))
            return string.Empty;

        var name = path.Trim().Trim('\\').Split('\\').LastOrDefault() ?? string.Empty;
        return IsDisplaySafe(name) ? $"«{name}»" : string.Empty;
    }
    private static string FriendlyOrigin(string value)
    {
        if (value.Contains("temporary", StringComparison.OrdinalIgnoreCase) ||
            value.Contains("temp", StringComparison.OrdinalIgnoreCase))
            return "Carpeta temporal";
        if (value.Contains("download", StringComparison.OrdinalIgnoreCase))
            return "Carpeta de descargas";
        if (value.Contains('\\') || value.Contains('/'))
            return DescribeFile(value);
        return IsDisplaySafe(value) ? value : string.Empty;
    }

    private static string FriendlyObjectType(string value) => value.ToUpperInvariant() switch
    {
        "ETHERNET" or "6" => "Conexión por cable",
        "WIRELESS80211" or "WIFI" or "71" => "Conexión inalámbrica",
        "BLUETOOTH" => "Bluetooth",
        "USB" => "USB",
        "LOOPBACK" => "Conexión interna del equipo",
        _ => IsDisplaySafe(value) ? value : string.Empty
    };

    private static bool IsDisplaySafe(string value)
    {
        if (string.IsNullOrWhiteSpace(value))
            return false;

        var upper = value.ToUpperInvariant();
        return !upper.Contains("0X", StringComparison.Ordinal) &&
               !upper.Contains("HRESULT", StringComparison.Ordinal) &&
               !upper.Contains("WIN32EXCEPTION", StringComparison.Ordinal) &&
               !upper.Contains("UNAUTHORIZEDACCESSEXCEPTION", StringComparison.Ordinal) &&
               !upper.Contains("SYSTEM.", StringComparison.Ordinal) &&
               !upper.Contains("FSCTL_", StringComparison.Ordinal) &&
               !upper.Contains("NTFS", StringComparison.Ordinal) &&
               !upper.Contains("USN", StringComparison.Ordinal) &&
               !upper.Contains("ETW", StringComparison.Ordinal) &&
               !upper.Contains("PID=", StringComparison.Ordinal) &&
               !upper.Contains("PROCESSIDENTITY", StringComparison.Ordinal) &&
               !upper.Contains("MICROSOFT-WINDOWS", StringComparison.Ordinal) &&
               !upper.Contains("FILE_REFERENCE", StringComparison.Ordinal) &&
               !upper.Contains("PARENT_REFERENCE", StringComparison.Ordinal) &&
               !upper.Contains("JOURNAL_ID", StringComparison.Ordinal) &&
               !upper.Contains("RECORD_ID", StringComparison.Ordinal) &&
               !upper.Contains("EVENT_ID", StringComparison.Ordinal) &&
               !upper.Contains("SESSIONID", StringComparison.Ordinal) &&
               !upper.Contains("THREADID", StringComparison.Ordinal) &&
               !upper.Contains("LOCAL=", StringComparison.Ordinal) &&
               !upper.Contains("REMOTE=", StringComparison.Ordinal) &&
               !upper.Contains("PORTS=", StringComparison.Ordinal) &&
               !upper.Contains("ADDRESSES=", StringComparison.Ordinal) &&
               !upper.Contains("ENDPOINT", StringComparison.Ordinal) &&
               !upper.Contains("TCP", StringComparison.Ordinal) &&
               !upper.Contains("UDP", StringComparison.Ordinal) &&
               !upper.Contains("KERNEL", StringComparison.Ordinal) &&
               !upper.Contains("ACCESS_DENIED", StringComparison.Ordinal);
    }
    private static Dictionary<string, string> ReadFields(string message)
    {
        var fields = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (Match match in MetadataPattern.Matches(message))
        {
            var key = match.Groups["key"].Value;
            var value = match.Groups["value"].Value.Trim();
            fields[key] = value;
        }

        if (fields.Count == 0)
        {
            foreach (var segment in message.Split(" · ", StringSplitOptions.RemoveEmptyEntries))
            {
                var separator = segment.IndexOf('=');
                if (separator <= 0)
                    continue;

                var key = segment[..separator].Trim();
                if (key.Length == 0 || key.Any(character => !char.IsLetterOrDigit(character) && character != '_'))
                    continue;

                fields[key] = segment[(separator + 1)..].Trim();
            }
        }

        return fields;
    }

    private static string GetField(string message, string key) => Get(ReadFields(message), key);

    private static string Get(IReadOnlyDictionary<string, string> fields, string key) =>
        fields.TryGetValue(key, out var value) ? value : string.Empty;

    private static string StripMetadata(string message)
    {
        var cleaned = MetadataPattern.Replace(message, " ");
        var visibleSegments = cleaned
            .Split(" · ", StringSplitOptions.RemoveEmptyEntries)
            .Select(segment => segment.Trim())
            .Where(segment => !IsKeyValueSegment(segment))
            .Where(segment => IsDisplaySafe(segment))
            .ToArray();

        cleaned = string.Join(" · ", visibleSegments);
        cleaned = RepeatedWhitespace.Replace(cleaned, " ").Trim();
        return cleaned.Trim(' ', '·', '|', ';');
    }

    private static bool IsKeyValueSegment(string segment)
    {
        var separator = segment.IndexOf('=');
        if (separator <= 0)
            return false;

        var key = segment[..separator].Trim();
        return key.Length > 0 &&
               key.All(character => char.IsLetterOrDigit(character) || character == '_');
    }
    private static Brush CreateBrush(byte red, byte green, byte blue)
    {
        var brush = new SolidColorBrush(Color.FromRgb(red, green, blue));
        brush.Freeze();
        return brush;
    }
}
