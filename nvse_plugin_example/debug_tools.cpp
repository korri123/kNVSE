#include "debug_tools.h"

#include <chrono>
#include <cstdio>
#include <deque>
#include <functional>
#if _DEBUG
#include <crtdbg.h>
#endif
#include <fstream>
#include <future>
#include <memory>
#include <sstream>
#include <string>
#include <thread>

#include "GameAPI.h"
#include "GameSettings.h"
#include "PluginAPI.h"
#include "GameScript.h"
#include "main.h"
#include "SafeWrite.h"
#include "utility.h"

namespace
{
    constexpr auto kPipeName = R"(\\.\pipe\kNVSE-debug)";
    constexpr auto kToolsFile = "kNVSE-debug-tools.txt";
    constexpr DWORD kBufferSize = 64 * 1024;
    constexpr auto kRequestTimeout = std::chrono::seconds(10);

    // the pipe serves and the input is hooked
    bool g_toolsOn = false;

    using RequestQueue = std::deque<std::function<void()>>;

    // Requests that read the frame: run where it is presented (kMessage_OnFramePresent).
    ICriticalSection g_presentQueueCS;
    RequestQueue g_presentQueue;

    // Same as NVSE's RunScriptLine, except the console-mode argument of Script::CompileAndRun is passed as an int:
    // NVSE passes a bool, the game compares the whole int against 1, so the garbage upper bytes leave console mode
    // off and commands such as GetPos print nothing.
    void RunConsoleLine(const char* text)
    {
        auto* console = *reinterpret_cast<ConsoleManager**>(0x11D8CE8);
        alignas(Script) UInt8 buffer[sizeof(Script)];
        auto* script = reinterpret_cast<Script*>(buffer);
        ThisStdCall(0x5AA0F0, script); // Script::Script
        ThisStdCall(0x484490, script); // TESForm::MarkAsTemporary
        ThisStdCall(0x5ABE50, script, text); // Script::SetText
        ThisStdCall(0x5AC400, script, console->scriptContext, 1, static_cast<TESObjectREFR*>(nullptr)); // Script::CompileAndRun
        ThisStdCall(0x5AA1A0, script); // Script::~Script
    }

    // Main thread: run the lines with the console mirrored into a file (MenuConsole::WriteToFile, the mechanism
    // behind the SCOF command), then return what was printed. Interface::PrintLine, which command results such as
    // GetPos use, only prints while the console is open or CombatController::bShowVerboseMessages is set, so the
    // flag is raised for the duration.
    std::string RunLines(const std::string& request)
    {
        auto* console = *reinterpret_cast<ConsoleManager**>(0x11D8CE8);
        if (!console)
            return "error\nconsole not initialized\n";
        const auto outputPath = DebugTools::TempFilePath("kNVSE-debug-console.txt");
        std::remove(outputPath.c_str());
        char previousOutputFile[sizeof(ConsoleManager::COFileName)] = {};
        memcpy(previousOutputFile, console->COFileName, sizeof(previousOutputFile));
        strcpy_s(console->COFileName, outputPath.c_str());
        auto& showVerboseMessages = *reinterpret_cast<bool*>(0x11F158C);
        const bool previousShowVerboseMessages = showVerboseMessages;
        showVerboseMessages = true;

        std::istringstream lines(request);
        std::string line;
        while (std::getline(lines, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty())
                RunConsoleLine(line.c_str());
        }

        showVerboseMessages = previousShowVerboseMessages;
        memcpy(console->COFileName, previousOutputFile, sizeof(previousOutputFile));

        std::ifstream output(outputPath, std::ios::binary);
        std::ostringstream reply;
        reply << "ok\n" << output.rdbuf();
        return reply.str();
    }

    // Main thread
    std::string RunToolCommand(const std::string& request)
    {
        if (request.starts_with("!mouse"))
        {
            long dx, dy, wheel = 0;
            if (sscanf_s(request.c_str(), "!mouse %ld %ld %ld", &dx, &dy, &wheel) < 2)
                return "error\nusage: !mouse <dx> <dy> [wheel]\n";
            DebugTools::Input::MoveMouse(dx, dy, wheel);
            return "ok\n";
        }
        return "error\nunknown command\n";
    }

    // Runs the request on the thread that drains the queue and returns its reply.
    std::string RunQueued(ICriticalSection& queueCS, RequestQueue& queue, std::function<std::string()> request)
    {
        auto result = std::make_shared<std::promise<std::string>>();
        auto future = result->get_future();
        {
            ScopedLock lock(queueCS);
            queue.emplace_back([request = std::move(request), result] { result->set_value(request()); });
        }
        if (future.wait_for(kRequestTimeout) != std::future_status::ready)
            return "timeout\nthe game did not run the request within 10 seconds\n";
        return future.get();
    }

    std::string HandleRequest(const std::string& request)
    {
        if (request.starts_with("!screenshot"))
        {
            float scale = 1;
            sscanf_s(request.c_str(), "!screenshot %f", &scale);
            return RunQueued(g_presentQueueCS, g_presentQueue, [scale] { return DebugTools::Capture::BackBuffer(scale); });
        }
        if (request.starts_with('!'))
            return RunQueued(g_executionQueueCS, g_synchronizedExecutionQueue, [request] { return RunToolCommand(request); });
        return RunQueued(g_executionQueueCS, g_synchronizedExecutionQueue, [request] { return RunLines(request); });
    }

    void ServeClient(HANDLE pipe)
    {
        std::string buffer(kBufferSize, '\0');
        while (true)
        {
            DWORD bytesRead = 0;
            if (!ReadFile(pipe, buffer.data(), kBufferSize, &bytesRead, nullptr) || bytesRead == 0)
                return;
            const auto reply = HandleRequest(buffer.substr(0, bytesRead));
            DWORD bytesWritten = 0;
            if (!WriteFile(pipe, reply.data(), static_cast<DWORD>(reply.size()), &bytesWritten, nullptr))
                return;
        }
    }

    void ServerLoop()
    {
        while (true)
        {
            HANDLE pipe = CreateNamedPipeA(kPipeName, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                                           1, kBufferSize, kBufferSize, 0, nullptr);
            if (pipe == INVALID_HANDLE_VALUE)
            {
                ERROR_LOG(FormatString("DebugTools: CreateNamedPipe failed (%u)", GetLastError()));
                return;
            }
            if (ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED)
                ServeClient(pipe);
            DisconnectNamedPipe(pipe);
            CloseHandle(pipe);
        }
    }

#if _DEBUG
    int __cdecl ReportHook(int reportType, char* message, int* returnValue)
    {
        if (reportType == _CRT_WARN)
            return FALSE;
        DebugPrint(std::string(reportType == _CRT_ASSERT ? "CRT assertion failed: " : "CRT error: ") + (message ? message : ""));
        *returnValue = 1; // _CrtDbgReport returns 1, so the failing site executes _CrtDbgBreak
        return TRUE; // handled: no dialog
    }
#endif

    constexpr auto kTestStartFile = "kNVSE-debug-start.txt";
    constexpr ULONGLONG kRequestMaxAgeSeconds = 120;
    constexpr UInt32 kContinueGame = 0x7D3190; // MenuButton:YesContinueGame
    const auto kLocalSavePath = reinterpret_cast<Setting*>(0x11C3F74); // sLocalSavePath:General
    constexpr auto kTestSavePath = "Saves\\kNVSE-test\\";

    std::string g_testCell;

    // Replaces the main menu's Continue. The save path is read where it is used (GetSaveDirectoryPath 0x84FF30, which
    // also creates the folder, and the save list), and the INI is read by now.
    void __cdecl StartTestGameInCell()
    {
        kLocalSavePath->Set(kTestSavePath);
        DebugPrint(FormatString("DebugTools: starting a new game in %s instead of continuing", g_testCell.c_str()));
        RunConsoleLine(("coc " + g_testCell).c_str());
    }
}

std::string DebugTools::TempFilePath(const char* name)
{
    char tempDir[MAX_PATH];
    GetTempPathA(MAX_PATH, tempDir);
    return std::string(tempDir) + name;
}

std::string DebugTools::TakeRequest(const char* name)
{
    const auto path = TempFilePath(name);
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &attributes))
        return {};
    std::string request;
    std::getline(std::ifstream(path), request);
    DeleteFileA(path.c_str());
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    const auto toSeconds = [](const FILETIME& time) { return ULARGE_INTEGER{time.dwLowDateTime, time.dwHighDateTime}.QuadPart / 10'000'000; };
    if (toSeconds(now) - toSeconds(attributes.ftLastWriteTime) > kRequestMaxAgeSeconds)
        return {};
    return request;
}

void DebugTools::StartTestGame()
{
    // taken either way, so a file left by a launch is not used by a later one that didn't ask for it
    g_testCell = TakeRequest(kTestStartFile);
    if (!g_toolsOn || g_testCell.empty())
        return;
    WriteRelJump(kContinueGame, StartTestGameInCell);
}

bool DebugTools::IsOn()
{
    return g_toolsOn;
}

void DebugTools::HandleMessage(unsigned int type)
{
    if (!g_toolsOn)
        return;
    if (type == NVSEMessagingInterface::kMessage_DeferredInit)
    {
        Input::Install();
    }
    else if (type == NVSEMessagingInterface::kMessage_OnFramePresent)
    {
        ScopedLock lock(g_presentQueueCS);
        for (; !g_presentQueue.empty(); g_presentQueue.pop_front())
            g_presentQueue.front()();
    }
}

void DebugTools::StartCommandPipe()
{
#if _DEBUG
    DebugPrint(FormatString("DebugTools: kNVSE Debug build, command pipe %s", kPipeName));
#else
    if (TakeRequest(kToolsFile).empty())
        return;
    DebugPrint(FormatString("DebugTools: kNVSE Release build, command pipe %s", kPipeName));
#endif
    g_toolsOn = true;
    std::thread(ServerLoop).detach();
}

void DebugTools::InstallAssertHook()
{
#if _DEBUG
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, ReportHook);
#endif
}
