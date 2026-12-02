using Monix.Desktop.Services;

namespace Monix.Desktop.Services.Detection;

/// <summary>
/// Descriptors, source requirements and conservative event classification for
/// Windows event-channel detectors. Event occurrence is confirmed; malicious
/// intent is never inferred solely from an Event Log record.
/// </summary>
public static class WindowsDetectionCatalog
{
    public const string Security = "Security";
    public const string TaskScheduler = "Microsoft-Windows-TaskScheduler/Operational";
    public const string Defender = "Microsoft-Windows-Windows Defender/Operational";
    public const string CodeIntegrity = "Microsoft-Windows-CodeIntegrity/Operational";
    public const string DeviceSetup = "Microsoft-Windows-DeviceSetupManager/Admin";
    public const string DriverFrameworks = "Microsoft-Windows-DriverFrameworks-UserMode/Operational";
    public const string StorageSpaces = "Microsoft-Windows-StorageSpaces-Driver/Operational";
    public const string StorageClassPnp = "Microsoft-Windows-Storage-ClassPnP/Operational";
    public const string Ntfs = "Microsoft-Windows-Ntfs/Operational";
    public const string BitLocker = "Microsoft-Windows-BitLocker/BitLocker Management";
    public const string Backup = "Microsoft-Windows-Backup/Operational";
    public const string VolumeSnapshot = "Microsoft-Windows-VolumeSnapshot-Driver/Operational";
    public const string Vss = "Microsoft-Windows-VSS/Operational";
    public const string DnsClient = "Microsoft-Windows-DNS-Client/Operational";
    public const string NetworkProfile = "Microsoft-Windows-NetworkProfile/Operational";
    public const string Wlan = "Microsoft-Windows-WLAN-AutoConfig/Operational";
    public const string RemoteSession = "Microsoft-Windows-TerminalServices-LocalSessionManager/Operational";
    public const string RemoteConnection = "Microsoft-Windows-TerminalServices-RemoteConnectionManager/Operational";
    public const string PowerShell = "Microsoft-Windows-PowerShell/Operational";
    public const string Appx = "Microsoft-Windows-AppXDeploymentServer/Operational";
    public const string BluetoothLowEnergy = "Microsoft-Windows-Bluetooth-BthLEPrepairing/Operational";
    public const string BluetoothPolicy = "Microsoft-Windows-Bluetooth-Policy/Operational";
    public const string Firewall = "Microsoft-Windows-Windows Firewall With Advanced Security/Firewall";
    public const string UserPnp = "Microsoft-Windows-UserPnp/DeviceInstall";
    public const string DeviceManagement = "Microsoft-Windows-DeviceManagement-Enterprise-Diagnostics-Provider/Admin";
    public const string StorageManagement = "Microsoft-Windows-StorageManagement/Operational";
    public const string ApplicationExperience = "Microsoft-Windows-Application-Experience/Program-Telemetry";

    public static IReadOnlyCollection<string> AllChannels { get; } =
    [
        "System",
        "Application",
        Security,
        TaskScheduler,
        Defender,
        CodeIntegrity,
        DeviceSetup,
        DriverFrameworks,
        StorageSpaces,
        StorageClassPnp,
        Ntfs,
        BitLocker,
        Backup,
        VolumeSnapshot,
        Vss,
        DnsClient,
        NetworkProfile,
        Wlan,
        RemoteSession,
        RemoteConnection,
        PowerShell,
        Appx,
        BluetoothLowEnergy,
        BluetoothPolicy,
        Firewall,
        UserPnp,
        DeviceManagement,
        StorageManagement,
        ApplicationExperience
    ];

    public static IReadOnlyList<IDetectionModule> CreateModules(WindowsEventChannelHub hub)
    {
        ArgumentNullException.ThrowIfNull(hub);

        return
        [
            Create(
                hub,
                "SECURITY-ACCOUNTS",
                "Security and Account Auditing",
                "SECURITY",
                "Logons, accounts and privileges",
                [Security],
                ClassifySecurity,
                "Requires read access to the Security channel and suitable Windows audit policy. Monix does not change audit policy or grant privileges."),

            Create(
                hub,
                "TASK-SCHEDULER",
                "Scheduled Task Monitoring",
                "TASKS",
                "Task registration and execution",
                [TaskScheduler],
                ClassifyTaskScheduler,
                "Requires Microsoft-Windows-TaskScheduler/Operational to be enabled. Existing tasks are not enumerated as changes."),

            Create(
                hub,
                "SERVICES-DRIVERS",
                "Services and Driver Events",
                "SERVICES",
                "Service Control Manager and kernel PnP",
                ["System", DriverFrameworks],
                ClassifyServicesDrivers,
                "Uses System service and driver events plus DriverFrameworks when enabled. Does not install a kernel driver."),

            Create(
                hub,
                "DEFENDER-INTEGRITY",
                "Defender and Code Integrity",
                "DEFENDER",
                "Threat reports and application control",
                [Defender, CodeIntegrity],
                ClassifyDefender,
                "Requires Windows Defender and Code Integrity event channels. A report is an observed security event, not an independent malware verdict."),

            Create(
                hub,
                "FIREWALL",
                "Windows Firewall Monitoring",
                "FIREWALL",
                "Firewall rules and policy changes",
                [Firewall, Security],
                ClassifyFirewall,
                "Firewall operational events are used where enabled. Security auditing events require additional audit policy and channel permissions."),

            Create(
                hub,
                "USB-PNP",
                "USB and Plug-and-Play Monitoring",
                "DEVICES",
                "Device installation and configuration",
                [DeviceSetup, UserPnp, DriverFrameworks, DeviceManagement],
                ClassifyDeviceEvent,
                "Uses PnP installation and device-management event channels. It does not claim to identify a physical user."),

            Create(
                hub,
                "BLUETOOTH",
                "Bluetooth Device Monitoring",
                "BLUETOOTH",
                "Bluetooth pairing and device events",
                [BluetoothLowEnergy, BluetoothPolicy, "System"],
                ClassifyBluetoothEvent,
                "Uses Bluetooth operational and system-provider events. Some Bluetooth policy channels may be disabled."),

            Create(
                hub,
                "BACKUP-RESTORE",
                "Backup, Restore and Snapshot Monitoring",
                "BACKUP",
                "Windows Backup, VSS and volume snapshots",
                [Backup, VolumeSnapshot, Vss, "System", "Application"],
                ClassifyBackupEvent,
                "Uses available Windows Backup, Volume Snapshot and VSS event sources. Missing providers do not prove that no third-party backup is running."),

            Create(
                hub,
                "DNS-NETWORK-EVENTS",
                "DNS and Network Event Monitoring",
                "NETWORK",
                "DNS client, network profile and WLAN",
                [DnsClient, NetworkProfile, Wlan],
                ClassifyNetwork,
                "DNS Client logging must be enabled for DNS query diagnostics. Network profile and WLAN state events are monitored separately."),

            Create(
                hub,
                "REMOTE-ACCESS",
                "Remote Access and RDP Monitoring",
                "NETWORK",
                "Remote Desktop sessions and authentication",
                [RemoteSession, RemoteConnection, Security],
                ClassifyRemoteAccess,
                "Uses Terminal Services event channels. Security logon-type detail additionally requires access to the Security channel."),

            Create(
                hub,
                "STORAGE-VOLUMES",
                "Storage, Volumes and BitLocker",
                "STORAGE",
                "NTFS, storage devices, volumes and encryption",
                [Ntfs, StorageSpaces, StorageClassPnp, BitLocker, StorageManagement, "System"],
                ClassifyStorage,
                "Uses storage, NTFS and BitLocker events. It does not replace SMART health monitoring or a full disk forensic acquisition."),

            Create(
                hub,
                "SOFTWARE-INSTALLATION",
                "Software Installation and Deployment",
                "SOFTWARE",
                "MSI, AppX and application deployment",
                ["Application", Appx, ApplicationExperience],
                ClassifySoftware,
                "Uses Windows Installer and AppX deployment event providers. Portable applications without installer events may not appear."),

            Create(
                hub,
                "POWERSHELL-EXECUTION",
                "PowerShell Script Execution Monitoring",
                "SCRIPTS",
                "PowerShell engine and script-block events",
                [PowerShell],
                ClassifyPowerShell,
                "Requires Microsoft-Windows-PowerShell/Operational and corresponding logging settings. Script contents are not copied into Monix to avoid capturing secrets.")
        ];
    }

    private static WindowsChannelDetectionModule Create(
        WindowsEventChannelHub hub,
        string id,
        string name,
        string category,
        string subcategory,
        IReadOnlyCollection<string> channels,
        Func<WindowsEventEntry, WindowsEventClassification?> classifier,
        string requirements)
    {
        var descriptor = new DetectionModuleDescriptor(
            id,
            name,
            category,
            subcategory,
            "activity",
            "Windows Event Log · " + string.Join("; ", channels),
            requirements,
            ["MONITOR", "DETECT", "DIAGNOSTIC", "INTEGRITY"]);

        return new WindowsChannelDetectionModule(descriptor, hub, channels, classifier);
    }

    private static WindowsEventClassification? ClassifySecurity(WindowsEventEntry entry)
    {
        if (!entry.Channel.Equals(Security, StringComparison.OrdinalIgnoreCase) ||
            !TryEventId(entry, out var id))
            return null;

        return id switch
        {
            4624 => Rule("SECURITY-LOGON-SUCCESS", "Inicio de sesión correcto", "INFO", "activity", "Autenticación"),
            4625 => Rule("SECURITY-LOGON-FAILED", "Inicio de sesión fallido", "WARNING", "activity", "Autenticación"),
            4634 or 4647 => Rule("SECURITY-LOGOFF", "Cierre de sesión", "INFO", "activity", "Autenticación"),
            4648 => Rule("SECURITY-EXPLICIT-CREDENTIALS", "Uso de credenciales explícitas", "INFO", "activity", "Credenciales"),
            4672 => Rule("SECURITY-SPECIAL-PRIVILEGES", "Asignación de privilegios especiales", "WARNING", "configuration", "Privilegios"),
            4720 => Rule("SECURITY-ACCOUNT-CREATED", "Cuenta de usuario creada", "WARNING", "configuration", "Cuentas"),
            4722 => Rule("SECURITY-ACCOUNT-ENABLED", "Cuenta de usuario habilitada", "WARNING", "configuration", "Cuentas"),
            4725 => Rule("SECURITY-ACCOUNT-DISABLED", "Cuenta de usuario deshabilitada", "INFO", "configuration", "Cuentas"),
            4726 => Rule("SECURITY-ACCOUNT-DELETED", "Cuenta de usuario eliminada", "WARNING", "configuration", "Cuentas"),
            4732 => Rule("SECURITY-GROUP-MEMBER-ADDED", "Miembro añadido a un grupo local", "WARNING", "configuration", "Grupos y privilegios"),
            4733 => Rule("SECURITY-GROUP-MEMBER-REMOVED", "Miembro eliminado de un grupo local", "INFO", "configuration", "Grupos y privilegios"),
            4740 => Rule("SECURITY-ACCOUNT-LOCKED", "Cuenta bloqueada", "WARNING", "activity", "Autenticación"),
            1102 => Rule("SECURITY-AUDIT-CLEARED", "Registro de auditoría de seguridad borrado", "CRITICAL", "integrity", "Integridad de auditoría"),
            _ => null
        };
    }

    private static WindowsEventClassification? ClassifyTaskScheduler(WindowsEventEntry entry)
    {
        if (!entry.Channel.Equals(TaskScheduler, StringComparison.OrdinalIgnoreCase) ||
            !TryEventId(entry, out var id))
            return null;

        return id switch
        {
            106 => Rule("TASK-REGISTERED", "Tarea programada registrada", "INFO", "configuration", "Programador de tareas"),
            140 => Rule("TASK-UPDATED", "Tarea programada modificada", "INFO", "configuration", "Programador de tareas"),
            141 => Rule("TASK-DELETED", "Tarea programada eliminada", "WARNING", "configuration", "Programador de tareas"),
            102 => Rule("TASK-COMPLETED", "Tarea programada completada", "INFO", "activity", "Ejecución de tareas"),
            200 => Rule("TASK-ACTION-STARTED", "Acción de tarea iniciada", "INFO", "activity", "Ejecución de tareas"),
            201 => Rule("TASK-ACTION-COMPLETED", "Acción de tarea finalizada", LevelSeverity(entry), "activity", "Ejecución de tareas"),
            203 => Rule("TASK-ACTION-FAILED", "Acción de tarea no iniciada", "WARNING", "diagnostics", "Ejecución de tareas"),
            _ => null
        };
    }

    private static WindowsEventClassification? ClassifyServicesDrivers(WindowsEventEntry entry)
    {
        var provider = entry.Provider ?? string.Empty;
        if (provider.Contains("Service Control Manager", StringComparison.OrdinalIgnoreCase) &&
            TryEventId(entry, out var serviceId))
        {
            return serviceId switch
            {
                7000 or 7001 or 7009 or 7011 or 7023 or 7024 =>
                    Rule("SERVICE-START-FAILED", "Servicio no pudo iniciarse", "WARNING", "diagnostics", "Servicios"),
                7031 or 7034 =>
                    Rule("SERVICE-UNEXPECTED-STOP", "Servicio se detuvo inesperadamente", "WARNING", "diagnostics", "Servicios"),
                7036 =>
                    Rule("SERVICE-STATE-CHANGED", "Estado de servicio modificado", "INFO", "activity", "Servicios"),
                7040 =>
                    Rule("SERVICE-START-TYPE-CHANGED", "Configuración de inicio de servicio modificada", "WARNING", "configuration", "Servicios"),
                7045 =>
                    Rule("SERVICE-INSTALLED", "Servicio nuevo instalado", "WARNING", "configuration", "Servicios"),
                _ => null
            };
        }

        if (provider.Contains("Kernel-PnP", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("DriverFrameworks", StringComparison.OrdinalIgnoreCase))
        {
            if (IsDiagnosticLevel(entry.Level))
                return Rule("DRIVER-DEVICE-EVENT", "Evento de controlador o dispositivo", LevelSeverity(entry), "diagnostics", "Controladores");
        }

        return null;
    }

    private static WindowsEventClassification? ClassifyDefender(WindowsEventEntry entry)
    {
        if (entry.Channel.Equals(Defender, StringComparison.OrdinalIgnoreCase) &&
            TryEventId(entry, out var defenderId))
        {
            return defenderId switch
            {
                1116 => Rule("DEFENDER-THREAT-DETECTED", "Microsoft Defender informó de una amenaza", "WARNING", "integrity", "Protección antivirus"),
                1117 => Rule("DEFENDER-ACTION-TAKEN", "Microsoft Defender aplicó una acción", "INFO", "integrity", "Protección antivirus"),
                1118 or 1119 => Rule("DEFENDER-ACTION-FAILED", "Microsoft Defender no pudo completar una acción", "ERROR", "diagnostics", "Protección antivirus"),
                1121 => Rule("DEFENDER-ATTACK-SURFACE-BLOCK", "Regla de reducción de superficie de ataque bloqueó una acción", "WARNING", "integrity", "Protección antivirus"),
                1122 => Rule("DEFENDER-ATTACK-SURFACE-AUDIT", "Regla de reducción de superficie de ataque registró una acción", "INFO", "activity", "Protección antivirus"),
                5001 => Rule("DEFENDER-REALTIME-DISABLED", "Protección en tiempo real deshabilitada", "WARNING", "configuration", "Estado de protección"),
                5004 => Rule("DEFENDER-PROTECTION-CHANGED", "Configuración de protección modificada", "INFO", "configuration", "Estado de protección"),
                5007 => Rule("DEFENDER-CONFIGURATION-CHANGED", "Configuración de Microsoft Defender modificada", "WARNING", "configuration", "Estado de protección"),
                _ => null
            };
        }

        if (entry.Channel.Equals(CodeIntegrity, StringComparison.OrdinalIgnoreCase) &&
            TryEventId(entry, out var integrityId))
        {
            return integrityId switch
            {
                3001 or 3002 => Rule("CODE-INTEGRITY-SIGNATURE-EVENT", "Verificación de integridad de código", LevelSeverity(entry), "integrity", "Integridad de código"),
                3033 or 3034 => Rule("CODE-INTEGRITY-VALIDATION", "Validación de firma de código", LevelSeverity(entry), "integrity", "Integridad de código"),
                3076 => Rule("CODE-INTEGRITY-AUDIT-BLOCK", "Política de integridad habría bloqueado un archivo", "INFO", "integrity", "Control de aplicaciones"),
                3077 => Rule("CODE-INTEGRITY-BLOCKED", "Política de integridad bloqueó un archivo", "WARNING", "integrity", "Control de aplicaciones"),
                _ when IsDiagnosticLevel(entry.Level) => Rule("CODE-INTEGRITY-DIAGNOSTIC", "Incidencia de integridad de código", LevelSeverity(entry), "diagnostics", "Integridad de código"),
                _ => null
            };
        }

        return null;
    }

    private static WindowsEventClassification? ClassifyFirewall(WindowsEventEntry entry)
    {
        if (entry.Channel.Equals(Security, StringComparison.OrdinalIgnoreCase) &&
            TryEventId(entry, out var securityId))
        {
            return securityId switch
            {
                4946 => Rule("FIREWALL-RULE-ADDED", "Regla de firewall añadida", "INFO", "configuration", "Reglas de firewall"),
                4947 => Rule("FIREWALL-RULE-CHANGED", "Regla de firewall modificada", "INFO", "configuration", "Reglas de firewall"),
                4948 => Rule("FIREWALL-RULE-DELETED", "Regla de firewall eliminada", "WARNING", "configuration", "Reglas de firewall"),
                _ => null
            };
        }

        if (!entry.Channel.Equals(Firewall, StringComparison.OrdinalIgnoreCase) ||
            !TryEventId(entry, out var id))
            return null;

        return id switch
        {
            2004 => Rule("FIREWALL-RULE-ADDED", "Regla de firewall añadida", "INFO", "configuration", "Reglas de firewall"),
            2005 => Rule("FIREWALL-RULE-CHANGED", "Regla de firewall modificada", "INFO", "configuration", "Reglas de firewall"),
            2006 => Rule("FIREWALL-RULE-DELETED", "Regla de firewall eliminada", "WARNING", "configuration", "Reglas de firewall"),
            2009 or 2010 => Rule("FIREWALL-POLICY-CHANGED", "Política o perfil de firewall modificado", "WARNING", "configuration", "Política de firewall"),
            _ when IsDiagnosticLevel(entry.Level) => Rule("FIREWALL-DIAGNOSTIC", "Incidencia del firewall de Windows", LevelSeverity(entry), "diagnostics", "Estado del firewall"),
            _ => null
        };
    }

    public static WindowsEventClassification? ClassifyDeviceEvent(WindowsEventEntry entry)
    {
        if (!IsOneOf(entry.Channel, DeviceSetup, UserPnp, DriverFrameworks, DeviceManagement))
            return null;

        if (IsDiagnosticLevel(entry.Level))
            return Rule("DEVICE-SETUP-DIAGNOSTIC", "Incidencia de instalación o configuración de dispositivo", LevelSeverity(entry), "diagnostics", "Dispositivos");

        var message = entry.Message ?? string.Empty;
        if (ContainsAny(message, "device was removed", "device removed", "dispositivo se quitó", "dispositivo retirado", "se desinstaló el dispositivo"))
            return Rule("DEVICE-DISCONNECTED", "Dispositivo desconectado o retirado", "INFO", "activity", "Conexión de dispositivos");

        if (ContainsAny(message, "device was started", "device started", "device configured", "dispositivo se inició", "dispositivo configurado", "se conectó el dispositivo"))
            return Rule("DEVICE-CONNECTED", "Dispositivo conectado o iniciado", "INFO", "activity", "Conexión de dispositivos");

        if (TryEventId(entry, out var id))
        {
            var known = id switch
            {
                20001 or 20003 => Rule("DEVICE-DRIVER-INSTALLED", "Controlador de dispositivo instalado", "INFO", "configuration", "Instalación de dispositivos"),
                20004 => Rule("DEVICE-DRIVER-FAILED", "Instalación de controlador fallida", "WARNING", "diagnostics", "Instalación de dispositivos"),
                20006 => Rule("DEVICE-DRIVER-REMOVED", "Controlador de dispositivo retirado", "INFO", "configuration", "Instalación de dispositivos"),
                _ => null
            };
            if (known is not null)
                return known;
        }

        return null;
    }

    public static WindowsEventClassification? ClassifyBluetoothEvent(WindowsEventEntry entry)
    {
        var isBluetoothChannel = IsOneOf(entry.Channel, BluetoothLowEnergy, BluetoothPolicy);
        var isBluetoothProvider = (entry.Provider ?? string.Empty).Contains("BTH", StringComparison.OrdinalIgnoreCase) ||
                                  (entry.Provider ?? string.Empty).Contains("Bluetooth", StringComparison.OrdinalIgnoreCase);

        if (!isBluetoothChannel && !isBluetoothProvider)
            return null;

        if (IsDiagnosticLevel(entry.Level))
            return Rule("BLUETOOTH-DIAGNOSTIC", "Incidencia de Bluetooth", LevelSeverity(entry), "diagnostics", "Bluetooth");

        var message = entry.Message ?? string.Empty;
        if (ContainsAny(message, "unpaired", "pairing removed", "pairing deleted", "desvinculado", "emparejamiento eliminado"))
            return Rule("BLUETOOTH-UNPAIRED", "Dispositivo Bluetooth desvinculado", "INFO", "configuration", "Emparejamiento Bluetooth");

        if (ContainsAny(message, "paired", "pairing completed", "pairing succeeded", "emparejado", "emparejamiento completado", "vinculado"))
            return Rule("BLUETOOTH-PAIRED", "Dispositivo Bluetooth emparejado", "INFO", "configuration", "Emparejamiento Bluetooth");

        if (ContainsAny(message, "disconnected", "connection lost", "desconectado", "conexión perdida"))
            return Rule("BLUETOOTH-DISCONNECTED", "Dispositivo Bluetooth desconectado", "INFO", "activity", "Conectividad Bluetooth");

        if (ContainsAny(message, "connected", "connection established", "conectado", "conexión establecida"))
            return Rule("BLUETOOTH-CONNECTED", "Dispositivo Bluetooth conectado", "INFO", "activity", "Conectividad Bluetooth");

        return Rule("BLUETOOTH-DEVICE-EVENT", "Actividad de dispositivo Bluetooth", "INFO", "activity", "Bluetooth");
    }

    public static WindowsEventClassification? ClassifyBackupEvent(WindowsEventEntry entry)
    {
        var provider = entry.Provider ?? string.Empty;
        var sourceMatches =
            provider.Contains("Backup", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("VSS", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("Volsnap", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("VolumeSnapshot", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("StorageManagement", StringComparison.OrdinalIgnoreCase);

        if (!sourceMatches)
            return null;

        var message = entry.Message ?? string.Empty;
        if (ContainsAny(message, "restore point was deleted", "restore point deleted", "delete restore point", "punto de restauración eliminado", "se eliminó el punto de restauración", "se ha eliminado el punto de restauración"))
            return Rule("BACKUP-RESTORE-POINT-DELETED", "Punto de restauración eliminado", "WARNING", "integrity", "Puntos de restauración");

        if (ContainsAny(message, "shadow copy was deleted", "shadow copy deleted", "delete shadow copy", "shadow copies were deleted", "copia sombra eliminada", "instantánea eliminada"))
            return Rule("BACKUP-SHADOW-COPY-DELETED", "Instantánea de volumen eliminada", "WARNING", "integrity", "Instantáneas de volumen");

        if (ContainsAny(message, "backup failed", "backup failure", "backup unsuccessful", "operation failed", "error al realizar la copia", "copia de seguridad fallida", "no se pudo completar la copia", "falló la copia"))
            return Rule("BACKUP-FAILED", "Copia de seguridad fallida", "ERROR", "diagnostics", "Resultado de copias");

        if (ContainsAny(message, "backup cancelled", "backup canceled", "operation cancelled", "operation canceled", "copia cancelada", "operación cancelada"))
            return Rule("BACKUP-CANCELLED", "Operación de copia cancelada", "WARNING", "activity", "Resultado de copias");

        if (ContainsAny(message, "backup completed", "backup succeeded", "successfully completed", "copia completada", "copia de seguridad correcta", "se completó correctamente"))
            return Rule("BACKUP-COMPLETED", "Copia de seguridad completada", "INFO", "activity", "Resultado de copias");

        if (ContainsAny(message, "backup started", "starting backup", "backup operation started", "inició la copia", "copia de seguridad iniciada"))
            return Rule("BACKUP-STARTED", "Copia de seguridad iniciada", "INFO", "activity", "Resultado de copias");

        if (ContainsAny(message, "restore point created", "restore point was created", "punto de restauración creado", "se creó el punto de restauración"))
            return Rule("BACKUP-RESTORE-POINT-CREATED", "Punto de restauración creado", "INFO", "configuration", "Puntos de restauración");

        if (IsDiagnosticLevel(entry.Level))
            return Rule("BACKUP-RECOVERY-DIAGNOSTIC", "Incidencia de copia o recuperación", LevelSeverity(entry), "diagnostics", "Copias y recuperación");

        if (TryEventId(entry, out var id) && id is 4 or 5 or 7 or 9 or 14 or 17 or 20 or 25 or 33 or 36 or 37)
            return Rule("BACKUP-RECOVERY-ACTIVITY", "Actividad de copia, instantánea o recuperación", "INFO", "activity", "Copias y recuperación");

        return null;
    }

    private static WindowsEventClassification? ClassifyNetwork(WindowsEventEntry entry)
    {
        var provider = entry.Provider ?? string.Empty;
        var sourceMatches =
            provider.Contains("DNS", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("NetworkProfile", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("WLAN", StringComparison.OrdinalIgnoreCase);

        if (!sourceMatches)
            return null;

        if (IsDiagnosticLevel(entry.Level))
            return Rule("DNS-NETWORK-DIAGNOSTIC", "Incidencia de DNS o conectividad", LevelSeverity(entry), "diagnostics", "Red y conectividad");

        return Rule("DNS-NETWORK-STATE", "Cambio de estado o configuración de red", "INFO", "configuration", "Red y conectividad");
    }

    private static WindowsEventClassification? ClassifyRemoteAccess(WindowsEventEntry entry)
    {
        if (entry.Channel.Equals(RemoteConnection, StringComparison.OrdinalIgnoreCase) &&
            TryEventId(entry, out var connectionId) && connectionId == 1149)
        {
            return Rule("REMOTE-RDP-AUTHENTICATED", "Autenticación RDP completada", "INFO", "activity", "Acceso remoto");
        }

        if (!entry.Channel.Equals(RemoteSession, StringComparison.OrdinalIgnoreCase) ||
            !TryEventId(entry, out var sessionId))
            return null;

        return sessionId switch
        {
            21 => Rule("REMOTE-RDP-LOGON", "Sesión RDP iniciada", "INFO", "activity", "Acceso remoto"),
            22 => Rule("REMOTE-RDP-SHELL-STARTED", "Shell de sesión RDP iniciada", "INFO", "activity", "Acceso remoto"),
            23 => Rule("REMOTE-RDP-LOGOFF", "Sesión RDP cerrada", "INFO", "activity", "Acceso remoto"),
            24 => Rule("REMOTE-RDP-DISCONNECTED", "Sesión RDP desconectada", "INFO", "activity", "Acceso remoto"),
            25 => Rule("REMOTE-RDP-RECONNECTED", "Sesión RDP reconectada", "INFO", "activity", "Acceso remoto"),
            39 or 40 => Rule("REMOTE-RDP-SESSION-STATE", "Estado de sesión remota modificado", "INFO", "activity", "Acceso remoto"),
            _ => null
        };
    }

    private static WindowsEventClassification? ClassifyStorage(WindowsEventEntry entry)
    {
        var provider = entry.Provider ?? string.Empty;
        var channelMatches = IsOneOf(entry.Channel, Ntfs, StorageSpaces, StorageClassPnp, BitLocker, StorageManagement);
        var providerMatches =
            provider.Contains("Ntfs", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("Storage", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("BitLocker", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("Disk", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("Stor", StringComparison.OrdinalIgnoreCase) ||
            provider.Contains("volmgr", StringComparison.OrdinalIgnoreCase);

        if (!channelMatches && !providerMatches)
            return null;

        if (IsDiagnosticLevel(entry.Level))
            return Rule("STORAGE-DIAGNOSTIC", "Incidencia de almacenamiento o volumen", LevelSeverity(entry), "diagnostics", "Almacenamiento");

        if (TryEventId(entry, out var id) && id is 55 or 57 or 98 or 129 or 140 or 153 or 157)
            return Rule("STORAGE-STATE-CHANGE", "Evento de dispositivo o volumen de almacenamiento", "INFO", "activity", "Almacenamiento");

        return null;
    }

    private static WindowsEventClassification? ClassifyPowerShell(WindowsEventEntry entry)
    {
        if (!entry.Channel.Equals(PowerShell, StringComparison.OrdinalIgnoreCase) ||
            !TryEventId(entry, out var id))
            return null;

        // Monix's own incremental Event Log readers invoke Get-WinEvent from
        // encoded helper scripts. Do not feed those internal queries back into
        // the activity stream as if they were user script execution.
        if (entry.Message.Contains("Get-WinEvent", StringComparison.OrdinalIgnoreCase) &&
            (entry.Message.Contains("FilterXPath", StringComparison.OrdinalIgnoreCase) ||
             entry.Message.Contains("ConvertTo-Json", StringComparison.OrdinalIgnoreCase)))
        {
            return null;
        }

        return id switch
        {
            4103 => Rule("POWERSHELL-MODULE-LOG", "Actividad de módulo PowerShell", LevelSeverity(entry), "activity", "Ejecución de scripts"),
            4104 => Rule("POWERSHELL-SCRIPTBLOCK", "Bloque de script PowerShell registrado", "INFO", "activity", "Ejecución de scripts"),
            4105 => Rule("POWERSHELL-INVOCATION-START", "Invocación de script PowerShell iniciada", "INFO", "activity", "Ejecución de scripts"),
            4106 => Rule("POWERSHELL-INVOCATION-END", "Invocación de script PowerShell finalizada", "INFO", "activity", "Ejecución de scripts"),
            _ => null
        };
    }

    private static WindowsEventClassification? ClassifySoftware(WindowsEventEntry entry)
    {
        var provider = entry.Provider ?? string.Empty;
        var installer = provider.Contains("MsiInstaller", StringComparison.OrdinalIgnoreCase) ||
                        provider.Contains("Windows Installer", StringComparison.OrdinalIgnoreCase);
        var appx = entry.Channel.Equals(Appx, StringComparison.OrdinalIgnoreCase) ||
                   provider.Contains("AppXDeployment", StringComparison.OrdinalIgnoreCase);
        var experience = entry.Channel.Equals(ApplicationExperience, StringComparison.OrdinalIgnoreCase) ||
                         provider.Contains("Application Experience", StringComparison.OrdinalIgnoreCase);

        if (!installer && !appx && !experience)
            return null;

        if (IsDiagnosticLevel(entry.Level))
            return Rule("SOFTWARE-DEPLOYMENT-FAILED", "Incidencia de instalación o actualización", LevelSeverity(entry), "diagnostics", "Instalación de software");

        if (installer && TryEventId(entry, out var id))
        {
            return id switch
            {
                1033 or 11707 => Rule("SOFTWARE-INSTALLED", "Aplicación instalada", "INFO", "configuration", "Instalación de software"),
                1034 or 11724 => Rule("SOFTWARE-REMOVED", "Aplicación desinstalada", "INFO", "configuration", "Instalación de software"),
                11708 or 11725 => Rule("SOFTWARE-DEPLOYMENT-FAILED", "Instalación o desinstalación fallida", "WARNING", "diagnostics", "Instalación de software"),
                _ => null
            };
        }

        return appx || experience
            ? Rule("SOFTWARE-DEPLOYMENT-ACTIVITY", "Actividad de despliegue de aplicación", "INFO", "configuration", "Instalación de software")
            : null;
    }

    private static WindowsEventClassification Rule(
        string id,
        string displayName,
        string severity,
        string nature,
        string subcategory) =>
        new(id, displayName, severity, "CONFIRMED", nature, subcategory);

    private static bool TryEventId(WindowsEventEntry entry, out int id) =>
        int.TryParse(entry.Id, System.Globalization.NumberStyles.Integer,
            System.Globalization.CultureInfo.InvariantCulture, out id);

    private static bool IsOneOf(string value, params string[] choices) =>
        choices.Any(choice => value.Equals(choice, StringComparison.OrdinalIgnoreCase));

    private static bool ContainsAny(string value, params string[] terms) =>
        terms.Any(term => value.Contains(term, StringComparison.OrdinalIgnoreCase));

    private static bool IsDiagnosticLevel(string level) =>
        level.Equals("Warning", StringComparison.OrdinalIgnoreCase) ||
        level.Equals("Error", StringComparison.OrdinalIgnoreCase) ||
        level.Equals("Critical", StringComparison.OrdinalIgnoreCase) ||
        level.Equals("Fatal", StringComparison.OrdinalIgnoreCase);

    private static string LevelSeverity(WindowsEventEntry entry) =>
        entry.Level.ToUpperInvariant() switch
        {
            "CRITICAL" or "FATAL" => "CRITICAL",
            "ERROR" => "ERROR",
            "WARNING" or "WARN" => "WARNING",
            _ => "INFO"
        };
}
