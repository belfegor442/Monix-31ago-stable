// Monix hardware helper: lee temperaturas y ventiladores via LibreHardwareMonitorLib.
// LibreHardwareMonitorLib (MPL-2.0) - https://github.com/LibreHardwareMonitor/LibreHardwareMonitor
// Protocolo: imprime una linea JSON por segundo en stdout y termina cuando muere el
// proceso padre Monix.exe o se rompe la tuberia:
//   {"cpu":-1,"cpuMax":-1,"gpu":-1,"storage":-1,"board":-1,"vrm":-1,"fans":[],"sensors":0}
// Valores -1 = sensor no disponible. Ejecutar como administrador para CPU/board/storage.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.Text;
using System.Threading;
using LibreHardwareMonitor.Hardware;

namespace MonixHw {
  internal static class Program {
    private static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    private static Computer computer;
    private static int parentId;

    private sealed class Collect {
      public double Cpu = -1;
      public double CpuMax = -1;
      public double Gpu = -1;
      public double Storage = -1;
      public double Board = -1;
      public double Vrm = -1;
      public readonly List<double> Fans = new List<double>();
      public readonly List<SensorReading> Readings = new List<SensorReading>();
      public double CpuLoad = -1;
      public double GpuLoad = -1;
      public int GpuLoadPriority = -1;
      public double CpuClock = -1;
      public double GpuClock = -1;
      public double VramUsed = -1;
      public double VramTotal = -1;
      public double Power = -1;
      public double StorageActivity = -1;
      public double RamLoad = -1;
      public double RamUsedMB = -1;
      public double RamTotalMB = -1;
      public double DiskReadMBps = -1;
      public double DiskWriteMBps = -1;
      public double DiskReadOps = -1;
      public double DiskWriteOps = -1;
      public double DiskQueue = -1;
      public double DiskTempMax = -1;
      public bool GpuCoreSeen;
      public double NetworkRxMBps = -1;
      public double NetworkTxMBps = -1;
      public double NetworkLoad = -1;
      public int Sensors;
    }

    private static int Main(string[] args) {
      for (int i = 0; i + 1 < args.Length; i++) {
        if (args[i] == "--parent") {
          int parsed;
          if (int.TryParse(args[i + 1], out parsed)) parentId = parsed;
        }
      }
      try { Console.OutputEncoding = Encoding.UTF8; } catch { }

      int openFailures = 0;
      while (ParentAlive()) {
        if (computer == null) {
          try {
            computer = new Computer {
              // CPU telemetry is supplied by AMD Ryzen Master SDK to avoid
              // concurrent SMU polling and invalid/duplicate CPU readings.
              IsCpuEnabled = false,
              IsGpuEnabled = true,
              IsStorageEnabled = true,
              IsMotherboardEnabled = true,
              IsControllerEnabled = true,
              IsNetworkEnabled = true
            };
            computer.Open();
          } catch {
            computer = null;
            openFailures++;
            if (openFailures > 120) return 2;
            Thread.Sleep(1000);
            continue;
          }
        }

        string line = null;
        try { line = ReadSensors(computer); } catch { }
        if (line != null) {
          try {
            Console.Out.WriteLine(line);
            Console.Out.Flush();
          } catch {
            break;
          }
        }
        Thread.Sleep(1000);
      }

      try { if (computer != null) computer.Close(); } catch { }
      return 0;
    }

    private static bool ParentAlive() {
      if (parentId <= 0) return true;
      try {
        using (Process p = Process.GetProcessById(parentId)) {
          return !p.HasExited;
        }
      } catch {
        return false;
      }
    }

    private static string ReadSensors(Computer c) {
      Collect col = new Collect();
      foreach (IHardware hw in c.Hardware) {
        Scan(hw, col);
      }

      StringBuilder sb = new StringBuilder(192);
      sb.Append("{\"cpu\":").Append(Fmt(col.Cpu));
      sb.Append(",\"cpuMax\":").Append(Fmt(col.CpuMax));
      sb.Append(",\"gpu\":").Append(Fmt(col.Gpu));
      sb.Append(",\"storage\":").Append(Fmt(col.Storage));
      sb.Append(",\"board\":").Append(Fmt(col.Board));
      sb.Append(",\"vrm\":").Append(Fmt(col.Vrm));
      sb.Append(",\"cpuLoad\":").Append(Fmt(col.CpuLoad));
      sb.Append(",\"gpuLoad\":").Append(Fmt(col.GpuLoad));
      sb.Append(",\"cpuClockMHz\":").Append(Fmt(col.CpuClock));
      sb.Append(",\"gpuClockMHz\":").Append(Fmt(col.GpuClock));
      sb.Append(",\"vramUsedMB\":").Append(Fmt(col.VramUsed));
      sb.Append(",\"vramTotalMB\":").Append(Fmt(col.VramTotal));
      sb.Append(",\"powerW\":").Append(Fmt(col.Power));
      sb.Append(",\"storageActivity\":").Append(Fmt(col.StorageActivity));
      sb.Append(",\"ramLoad\":").Append(Fmt(col.RamLoad));
      sb.Append(",\"ramUsedMB\":").Append(Fmt(col.RamUsedMB));
      sb.Append(",\"ramTotalMB\":").Append(Fmt(col.RamTotalMB));
      sb.Append(",\"diskReadMBps\":").Append(Fmt(col.DiskReadMBps));
      sb.Append(",\"diskWriteMBps\":").Append(Fmt(col.DiskWriteMBps));
      sb.Append(",\"diskReadOps\":").Append(Fmt(col.DiskReadOps));
      sb.Append(",\"diskWriteOps\":").Append(Fmt(col.DiskWriteOps));
      sb.Append(",\"diskQueue\":").Append(Fmt(col.DiskQueue));
      sb.Append(",\"diskTempMax\":").Append(Fmt(col.DiskTempMax));
      sb.Append(",\"networkRxMBps\":").Append(Fmt(col.NetworkRxMBps));
      sb.Append(",\"networkTxMBps\":").Append(Fmt(col.NetworkTxMBps));
      sb.Append(",\"networkLoad\":").Append(Fmt(col.NetworkLoad));
      sb.Append(",\"readings\":[");
      for (int i = 0; i < col.Readings.Count; i++) {
        if (i > 0) sb.Append(',');
        SensorReading reading = col.Readings[i];
        sb.Append("{\"identifier\":\"").Append(EscapeJson(reading.Identifier));
        sb.Append("\",\"hardware\":\"").Append(EscapeJson(reading.Hardware));
        sb.Append("\",\"name\":\"").Append(EscapeJson(reading.Name));
        sb.Append("\",\"type\":\"").Append(EscapeJson(reading.Type));
        sb.Append("\",\"unit\":\"").Append(EscapeJson(reading.Unit));
        sb.Append("\",\"value\":").Append(Fmt(reading.Value)).Append('}');
      }
      sb.Append("],\"fans\":[");
      for (int i = 0; i < col.Fans.Count; i++) {
        if (i > 0) sb.Append(',');
        sb.Append(((int)Math.Round(col.Fans[i])).ToString(Inv));
      }
      sb.Append("],\"sensors\":").Append(col.Sensors.ToString(Inv)).Append('}');
      return sb.ToString();
    }

    private sealed class SensorReading {
      public string Identifier;
      public string Hardware;
      public string Name;
      public string Type;
      public string Unit;
      public double Value;
    }

    private static string Fmt(double v) {
      return double.IsNaN(v) || double.IsInfinity(v) || v < 0.0 ? "-1" : v.ToString("0.###", Inv);
    }

    private static string EscapeJson(string value) {
      if (value == null) return "";
      return value.Replace("\\", "\\\\").Replace("\"", "\\\"")
        .Replace("\r", "\\r").Replace("\n", "\\n").Replace("\t", "\\t");
    }

    private static string UnitFor(SensorType type) {
      string name = type.ToString();
      if (name == "Temperature") return "°C";
      if (name == "Fan") return "RPM";
      if (name == "Load") return "%";
      if (name == "Clock") return "MHz";
      if (name == "Power") return "W";
      if (name == "Voltage") return "V";
      if (name == "Current") return "A";
      if (name == "Throughput") return "MB/s";
      if (name == "Data" || name == "SmallData") return "MB";
      return "";
    }

    private static void Scan(IHardware hw, Collect col) {
      try { hw.Update(); } catch { }
      foreach (ISensor s in hw.Sensors) {
        if (!s.Value.HasValue) continue;
        float v = s.Value.Value;
        if (float.IsNaN(v) || float.IsInfinity(v) || v < 0.0f) continue;
        if (s.SensorType == SensorType.Temperature && v <= 0.0f) continue;
        // Zero MHz from an unavailable/effective-clock probe is not a usable clock reading.
        if (s.SensorType == SensorType.Clock && v <= 0.0f) continue;
        col.Sensors++;
        if (col.Readings.Count < 256) {
          col.Readings.Add(new SensorReading {
            Identifier = (s.Identifier != null ? s.Identifier.ToString() : hw.Identifier.ToString()) + "|" + s.SensorType.ToString() + "|" + (s.Name ?? "(sin nombre)"),
            Hardware = (hw.HardwareType.ToString() + " · " + hw.Name),
            Name = s.Name ?? "(sin nombre)",
            Type = s.SensorType.ToString(),
            Unit = UnitFor(s.SensorType),
            Value = v
          });
        }
        if (s.SensorType == SensorType.Temperature) {
          AddTemp(hw.HardwareType, s.Name, v, col);
        } else if (s.SensorType == SensorType.Fan) {
          if (v > 0.0f) col.Fans.Add(v);
        } else if (s.SensorType == SensorType.Load) {
          AddLoad(hw.HardwareType, s.Name, v, col);
        } else if (s.SensorType == SensorType.Clock) {
          AddClock(hw.HardwareType, s.Name, v, col);
        } else if (s.SensorType == SensorType.SmallData || s.SensorType == SensorType.Data) {
          AddData(hw.HardwareType, s.Name, v, col);
        } else if (s.SensorType == SensorType.Power) {
          if (v > 0.0f && (col.Power < 0.0 || hw.HardwareType == HardwareType.Cpu)) col.Power = v;
        } else if (s.SensorType == SensorType.Throughput) {
          if (v >= 0.0f) {
            if (hw.HardwareType == HardwareType.Storage) {
              col.StorageActivity = Math.Max(col.StorageActivity, v);
              if ((s.Name ?? "").IndexOf("Read", StringComparison.OrdinalIgnoreCase) >= 0) col.DiskReadMBps = Math.Max(col.DiskReadMBps, v);
              if ((s.Name ?? "").IndexOf("Write", StringComparison.OrdinalIgnoreCase) >= 0) col.DiskWriteMBps = Math.Max(col.DiskWriteMBps, v);
            }
            if ((hw.HardwareType.ToString().IndexOf("Network", StringComparison.OrdinalIgnoreCase) >= 0)) {
              if ((s.Name ?? "").IndexOf("Receive", StringComparison.OrdinalIgnoreCase) >= 0 || (s.Name ?? "").IndexOf("Rx", StringComparison.OrdinalIgnoreCase) >= 0) col.NetworkRxMBps = Math.Max(col.NetworkRxMBps, v);
              if ((s.Name ?? "").IndexOf("Transmit", StringComparison.OrdinalIgnoreCase) >= 0 || (s.Name ?? "").IndexOf("Tx", StringComparison.OrdinalIgnoreCase) >= 0) col.NetworkTxMBps = Math.Max(col.NetworkTxMBps, v);
            }
          }
        }
      }
      if (hw.SubHardware != null) {
        foreach (IHardware sub in hw.SubHardware) {
          Scan(sub, col);
        }
      }
    }

    private static void AddLoad(HardwareType type, string name, float v, Collect col) {
      if (v < 0.0f || v > 100.0f) return;
      if (type == HardwareType.Memory) col.RamLoad = Math.Max(col.RamLoad, v);
      if (type == HardwareType.Cpu) {
        // CPU Total is the system-wide load. Core Max is a single busy core
        // and must never be presented as total CPU utilization.
        if (string.Equals(name, "CPU Total", StringComparison.OrdinalIgnoreCase))
          col.CpuLoad = v;
      }
      if (type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel) {
        // Prefer the GPU Core sensor. D3D 3D is a fallback for adapters that
        // do not expose GPU Core. Memory-controller, bus and power sensors are
        // independent metrics, not GPU core utilization.
        int adapterPriority = type == HardwareType.GpuNvidia ? 300 :
          type == HardwareType.GpuAmd ? 200 : 100;
        string sensorName = name ?? "";
        int candidatePriority = string.Equals(sensorName, "GPU Core", StringComparison.OrdinalIgnoreCase)
          ? adapterPriority + 100
          : string.Equals(sensorName, "D3D 3D", StringComparison.OrdinalIgnoreCase)
            ? adapterPriority : -1;
        if (candidatePriority > col.GpuLoadPriority) {
          col.GpuLoadPriority = candidatePriority;
          col.GpuLoad = v;
        } else if (candidatePriority >= 0 && candidatePriority == col.GpuLoadPriority) {
          col.GpuLoad = Math.Max(col.GpuLoad, v);
        }
      }
      if (type == HardwareType.Storage) {
        string n = name ?? "";
        if (n.IndexOf("Read", StringComparison.OrdinalIgnoreCase) >= 0) col.DiskReadOps = Math.Max(col.DiskReadOps, v);
        if (n.IndexOf("Write", StringComparison.OrdinalIgnoreCase) >= 0) col.DiskWriteOps = Math.Max(col.DiskWriteOps, v);
        if (n.IndexOf("Queue", StringComparison.OrdinalIgnoreCase) >= 0) col.DiskQueue = Math.Max(col.DiskQueue, v);
      }
      if (type.ToString().IndexOf("Network", StringComparison.OrdinalIgnoreCase) >= 0) col.NetworkLoad = Math.Max(col.NetworkLoad, v);
    }


    private static void AddClock(HardwareType type, string name, float v, Collect col) {
      if (v <= 0.0f) return;
      string sensorName = name ?? "";
      if (type == HardwareType.Cpu && v > col.CpuClock) col.CpuClock = v;
      if ((type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel) &&
          string.Equals(sensorName, "GPU Core", StringComparison.OrdinalIgnoreCase) &&
          v > col.GpuClock) {
        // GPU Memory Clock (e.g. 7001 MHz) must never be shown as the GPU core clock.
        col.GpuClock = v;
      }
    }

    private static void AddData(HardwareType type, string name, float v, Collect col) {
      if (v < 0.0f) return;
      string n = name ?? "";
      if (type == HardwareType.Memory) {
        if (n.IndexOf("Used", StringComparison.OrdinalIgnoreCase) >= 0) col.RamUsedMB = Math.Max(col.RamUsedMB, v);
        else if (n.IndexOf("Total", StringComparison.OrdinalIgnoreCase) >= 0) col.RamTotalMB = Math.Max(col.RamTotalMB, v);
      }
      if (type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel) {
        if (n.IndexOf("Used", StringComparison.OrdinalIgnoreCase) >= 0 && n.IndexOf("Memory", StringComparison.OrdinalIgnoreCase) >= 0)
          col.VramUsed = Math.Max(col.VramUsed, v);
        else if (n.IndexOf("Memory", StringComparison.OrdinalIgnoreCase) >= 0 && n.IndexOf("Total", StringComparison.OrdinalIgnoreCase) >= 0)
          col.VramTotal = Math.Max(col.VramTotal, v);
      }
    }

    private static void AddTemp(HardwareType type, string name, float v, Collect col) {
      if (v <= 0.0f || v > 150.0f) return;
      string n = name != null ? name : "";
      bool coreLike =
        n.IndexOf("Package", StringComparison.OrdinalIgnoreCase) >= 0 ||
        n.IndexOf("Tctl", StringComparison.OrdinalIgnoreCase) >= 0 ||
        n.IndexOf("Tdie", StringComparison.OrdinalIgnoreCase) >= 0 ||
        n.IndexOf("Core", StringComparison.OrdinalIgnoreCase) >= 0;

      if (type == HardwareType.Cpu) {
        if (v > col.CpuMax) col.CpuMax = v;
        if (coreLike && v > col.Cpu) col.Cpu = v;
      } else if (type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel) {
        bool isCore = n.IndexOf("Core", StringComparison.OrdinalIgnoreCase) >= 0;
        if (isCore) {
          // Core wins over hotspot/edge regardless of sensor iteration order.
          col.Gpu = col.GpuCoreSeen ? Math.Max(col.Gpu, v) : v;
          col.GpuCoreSeen = true;
        } else if (col.Gpu < 0.0) {
          col.Gpu = v;
        }
      } else if (type == HardwareType.Storage) {
        if (v > col.Storage) col.Storage = v;
      } else if (type == HardwareType.Motherboard || type == HardwareType.SuperIO) {
        if (n.IndexOf("VRM", StringComparison.OrdinalIgnoreCase) >= 0) {
          if (v > col.Vrm) col.Vrm = v;
        } else if (v > col.Board) {
          col.Board = v;
        }
      }
    }
  }
}
