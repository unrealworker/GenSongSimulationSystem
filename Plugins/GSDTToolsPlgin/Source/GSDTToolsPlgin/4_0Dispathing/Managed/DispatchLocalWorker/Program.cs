using System;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using AGVAlgorithm;

namespace DispatchLocalWorker;

internal static class Program
{
	private const string Prefix = "GSDT_LOCAL\t";
	private static readonly object WriteLock = new object();
	private static readonly object ServerLock = new object();
	private static ServerHelper? serverHelper;
	private static global::System.Threading.Tasks.Task<ServerHelper>? serverWarmupTask;
	private static string logFilePath = "";
	private static Stream? protocolStream;

	private static int Main(string[] args)
	{
		try
		{
			Console.InputEncoding = Encoding.UTF8;
			Console.OutputEncoding = Encoding.UTF8;
			Directory.CreateDirectory(Path.Combine(AppContext.BaseDirectory, "Log"));
			Directory.CreateDirectory(Path.Combine(AppContext.BaseDirectory, "Errors"));
			logFilePath = Path.Combine(AppContext.BaseDirectory, "Log", "DispatchLocalWorker.log");
			Log("worker started");
			ServerHelper.LocalBridgeMode = true;
			StartServerWarmup();

			string? inputPipeName = TryReadArg(args, "--inputPipe");
			string? outputPipeName = TryReadArg(args, "--outputPipe");
			if (!string.IsNullOrWhiteSpace(inputPipeName) && !string.IsNullOrWhiteSpace(outputPipeName))
			{
				RunNamedPipes(inputPipeName, outputPipeName);
				return 0;
			}

			string? pipeName = TryReadArg(args, "--pipe");
			if (!string.IsNullOrWhiteSpace(pipeName))
			{
				RunNamedPipe(pipeName);
				return 0;
			}

			string? line;
			string pendingCommand = "";
			while ((line = Console.ReadLine()) != null)
			{
				if (string.IsNullOrWhiteSpace(line))
				{
					continue;
				}

				pendingCommand += NormalizeInputFragment(line);
				if (IsCompleteJsonObject(pendingCommand))
				{
					HandleCommand(pendingCommand);
					pendingCommand = "";
				}
			}

			Log("stdin closed");
			return 0;
		}
		catch (Exception ex)
		{
			Log("fatal: " + ex);
			WriteProtocol(new
			{
				kind = "error",
				id = 0,
				error = ex.ToString()
			});
			return 1;
		}
	}

	private static string? TryReadArg(string[] args, string name)
	{
		for (int i = 0; i < args.Length; i++)
		{
			if (args[i] == name && i + 1 < args.Length)
			{
				return args[i + 1];
			}
		}

		return null;
	}

	private static void RunNamedPipes(string inputPipeName, string outputPipeName)
	{
		Log("named pipes waiting: input=" + inputPipeName + " output=" + outputPipeName);
		using NamedPipeServerStream inputPipe = new NamedPipeServerStream(inputPipeName, PipeDirection.In, 1, PipeTransmissionMode.Byte, PipeOptions.None);
		using NamedPipeServerStream outputPipe = new NamedPipeServerStream(outputPipeName, PipeDirection.Out, 1, PipeTransmissionMode.Byte, PipeOptions.None);

		inputPipe.WaitForConnection();
		Log("input pipe connected");
		outputPipe.WaitForConnection();
		Log("output pipe connected");

		protocolStream = outputPipe;
		while (inputPipe.IsConnected)
		{
			string? command = ReadMessage(inputPipe);
			if (command == null)
			{
				break;
			}
			HandleCommand(command);
		}

		Log("named pipes disconnected");
	}

	private static void RunNamedPipe(string pipeName)
	{
		Log("named pipe waiting: " + pipeName);
		using NamedPipeServerStream pipe = new NamedPipeServerStream(pipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.None);
		protocolStream = pipe;
		pipe.WaitForConnection();
		Log("named pipe connected");

		while (pipe.IsConnected)
		{
			string? command = ReadMessage(pipe);
			if (command == null)
			{
				break;
			}
			HandleCommand(command);
		}

		Log("named pipe disconnected");
	}

	private static string? ReadMessage(Stream stream)
	{
		byte[] lengthBytes = new byte[4];
		if (!ReadExact(stream, lengthBytes, 4))
		{
			return null;
		}

		int length = BitConverter.ToInt32(lengthBytes, 0);
		if (length <= 0 || length > 64 * 1024 * 1024)
		{
			throw new InvalidDataException("Invalid message length: " + length);
		}

		byte[] payload = new byte[length];
		if (!ReadExact(stream, payload, length))
		{
			return null;
		}

		return Encoding.UTF8.GetString(payload);
	}

	private static bool ReadExact(Stream stream, byte[] buffer, int length)
	{
		int offset = 0;
		while (offset < length)
		{
			int read = stream.Read(buffer, offset, length - offset);
			if (read <= 0)
			{
				return false;
			}
			offset += read;
		}

		return true;
	}

	private static void HandleCommand(string line)
	{
		int id = 0;
		try
		{
			line = line.TrimStart('\uFEFF');
			int jsonStart = line.IndexOf('{');
			if (jsonStart > 0)
			{
				line = line[jsonStart..];
			}
			using JsonDocument document = JsonDocument.Parse(line);
			JsonElement root = document.RootElement;
			id = root.GetProperty("id").GetInt32();
			string command = root.GetProperty("command").GetString() ?? "";
			string body = root.TryGetProperty("body", out JsonElement bodyElement) ? bodyElement.GetString() ?? "" : "";
			Log("command " + id + " " + command);

			string payload = command switch
			{
				"initialize" => Initialize(),
				"updateMapFile" => UpdateMapFile(body),
				"addVehicle" => RequireServer().LocalAddVehicle(body),
				"addTask" => RequireServer().LocalAddTask(body),
				"removeTask" => RequireServer().LocalRemoveTask(body),
				"removeVehicle" => RequireServer().LocalRemoveVehicle(body),
				"resetSim" => RequireServer().LocalResetSim(),
				"start" => RequireServer().LocalStart(body),
				"stop" => RequireServer().LocalStop(),
				_ => JsonSerializer.Serialize(new { success = false, message = "Unknown command: " + command })
			};

			WriteProtocol(new
			{
				kind = "response",
				id,
				success = true,
				payload,
				error = ""
			});
		}
		catch (Exception ex)
		{
			Log("command failed " + id + ": " + ex);
			WriteProtocol(new
			{
				kind = "response",
				id,
				success = false,
				payload = "",
				error = ex.Message
			});
		}
	}

	private static string NormalizeInputFragment(string line)
	{
		line = line.TrimStart('\uFEFF');
		int jsonStart = line.IndexOf('{');
		if (jsonStart > 0)
		{
			line = line[jsonStart..];
		}
		return line.Trim();
	}

	private static bool IsCompleteJsonObject(string value)
	{
		bool inString = false;
		bool escaped = false;
		int depth = 0;
		bool seenOpen = false;

		foreach (char c in value)
		{
			if (escaped)
			{
				escaped = false;
				continue;
			}

			if (c == '\\' && inString)
			{
				escaped = true;
				continue;
			}

			if (c == '"')
			{
				inString = !inString;
				continue;
			}

			if (inString)
			{
				continue;
			}

			if (c == '{')
			{
				seenOpen = true;
				depth++;
			}
			else if (c == '}')
			{
				depth--;
			}
		}

		return seenOpen && depth == 0 && !inString;
	}

	private static string Initialize()
	{
		StartServerWarmup();
		return JsonSerializer.Serialize(new { success = true, message = "initialized" });
	}

	private static string UpdateMapFile(string filePath)
	{
		Stopwatch stopwatch = Stopwatch.StartNew();
		if (string.IsNullOrWhiteSpace(filePath))
		{
			return JsonSerializer.Serialize(new { result = false, msg = "Map file path is empty." });
		}

		filePath = Path.GetFullPath(filePath);
		if (!File.Exists(filePath))
		{
			return JsonSerializer.Serialize(new { result = false, msg = "Map file does not exist: " + filePath });
		}

		string mapJson = File.ReadAllText(filePath, Encoding.UTF8);
		Log("updateMapFile read complete: " + stopwatch.ElapsedMilliseconds + "ms length=" + mapJson.Length + " path=" + filePath);
		string payload = RequireServer().LocalUpdateMap(mapJson);
		Log("updateMapFile algorithm complete: " + stopwatch.ElapsedMilliseconds + "ms");
		return payload;
	}

	private static ServerHelper RequireServer()
	{
		if (serverHelper != null)
		{
			return serverHelper;
		}

		global::System.Threading.Tasks.Task<ServerHelper> warmupTask = StartServerWarmup();
		return warmupTask.GetAwaiter().GetResult();
	}

	private static global::System.Threading.Tasks.Task<ServerHelper> StartServerWarmup()
	{
		lock (ServerLock)
		{
			if (serverWarmupTask != null)
			{
				return serverWarmupTask;
			}

			serverWarmupTask = global::System.Threading.Tasks.Task.Run(() =>
			{
				Log("server warmup started");
				ServerHelper.LocalBridgeMode = true;
				ServerHelper helper = new ServerHelper();
				helper.LocalAgvStatusPayload -= HandleAgvStatusPayload;
				helper.LocalAgvStatusPayload += HandleAgvStatusPayload;
				helper.LocalDispatchDiagnosticPayload -= HandleDispatchDiagnosticPayload;
				helper.LocalDispatchDiagnosticPayload += HandleDispatchDiagnosticPayload;
				serverHelper = helper;
				Log("server warmup completed");
				return helper;
			});

			return serverWarmupTask;
		}
	}

	private static void HandleAgvStatusPayload(string payload)
	{
		WriteProtocol(new
		{
			kind = "event",
			name = "agvStatus",
			payload
		});
	}

	private static void HandleDispatchDiagnosticPayload(string payload)
	{
		WriteProtocol(new
		{
			kind = "event",
			name = "dispatchDiagnostic",
			payload
		});
	}

	private static void WriteProtocol(object message)
	{
		string json = JsonSerializer.Serialize(message);
		lock (WriteLock)
		{
			try
			{
				if (protocolStream != null)
				{
					byte[] payload = Encoding.UTF8.GetBytes(json);
					byte[] length = BitConverter.GetBytes(payload.Length);
					protocolStream.Write(length, 0, length.Length);
					protocolStream.Write(payload, 0, payload.Length);
					protocolStream.Flush();
					Log("protocol write ok: " + json);
					return;
				}

				Console.Out.WriteLine(Prefix + json);
				Console.Out.Flush();
			}
			catch (Exception ex)
			{
				Log("protocol write failed: " + ex);
			}
		}
	}

	private static void Log(string message)
	{
		try
		{
			if (!string.IsNullOrEmpty(logFilePath))
			{
				File.AppendAllText(logFilePath, DateTime.Now.ToString("O") + " " + message + Environment.NewLine, Encoding.UTF8);
			}
		}
		catch
		{
		}
	}
}
