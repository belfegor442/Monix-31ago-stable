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
              IsCpuEnabled = true,
              IsGpuEnabled = true,
              IsStorageEnabled = true,
              IsMotherboardEnabled = true,
              IsControllerEnabled = true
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
      sb.Append(",\"fans\":[");
      for (int i = 0; i < col.Fans.Count; i++) {
        if (i > 0) sb.Append(',');
        sb.Append(((int)Math.Round(col.Fans[i])).ToString(Inv));
      }
      sb.Append("],\"sensors\":").Append(col.Sensors.ToString(Inv)).Append('}');
      return sb.ToString();
    }

    private static string Fmt(double v) {
      return v > 0.0 ? v.ToString("0.#", Inv) : "-1";
    }

    private static void Scan(IHardware hw, Collect col) {
      try { hw.Update(); } catch { }
      foreach (ISensor s in hw.Sensors) {
        if (!s.Value.HasValue) continue;
        float v = s.Value.Value;
        if (s.SensorType == SensorType.Temperature) {
          AddTemp(hw.HardwareType, s.Name, v, col);
        } else if (s.SensorType == SensorType.Fan) {
          if (v > 0.0f) col.Fans.Add(v);
        }
      }
      if (hw.SubHardware != null) {
        foreach (IHardware sub in hw.SubHardware) {
          Scan(sub, col);
        }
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
        col.Sensors++;
        if (v > col.CpuMax) col.CpuMax = v;
        if (coreLike && v > col.Cpu) col.Cpu = v;
      } else if (type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel) {
        col.Sensors++;
        bool isCore = n.IndexOf("Core", StringComparison.OrdinalIgnoreCase) >= 0;
        if (isCore) {
          if (v > col.Gpu) col.Gpu = v;
        } else if (col.Gpu < 0.0 && v > col.Gpu) {
          col.Gpu = v;
        }
      } else if (type == HardwareType.Storage) {
        col.Sensors++;
        if (v > col.Storage) col.Storage = v;
      } else if (type == HardwareType.Motherboard || type == HardwareType.SuperIO) {
        col.Sensors++;
        if (n.IndexOf("VRM", StringComparison.OrdinalIgnoreCase) >= 0) {
          if (v > col.Vrm) col.Vrm = v;
        } else if (v > col.Board) {
          col.Board = v;
        }
      }
    }
  }
}
