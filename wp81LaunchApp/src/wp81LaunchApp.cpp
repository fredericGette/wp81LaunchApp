// Starts, suspends, resumes, terminates or closes an AppX application (Windows Phone 8.1) from a command line.
//   wp81LaunchApp <AUMID> [arguments]                  launch
//   wp81LaunchApp /state|/suspend|/resume|/terminate|/close <AUMID|PackageFullName>
// Launch uses IApplicationActivationManager (ApplicationActivationClient), the other commands IPackageDebugSettings
// (PackageDebugSettings), both implemented by C:\Windows\System32\AppXExecutionClient.dll.

#include "AppxExecution.h"

#include <stdio.h>

static void Usage()
{
    wprintf(L"Usage:\n"
            L"  wp81LaunchApp <AUMID> [arguments]            launch the application\n"
            L"  wp81LaunchApp /state     <AUMID|PackageFullName>\n"
            L"  wp81LaunchApp /suspend   <AUMID|PackageFullName>   the application receives its Suspending event\n"
            L"  wp81LaunchApp /resume    <AUMID|PackageFullName>\n"
            L"  wp81LaunchApp /terminate <AUMID|PackageFullName>   terminate without Suspending event\n"
            L"  wp81LaunchApp /close     <AUMID|PackageFullName>   suspend, then terminate (clean close)\n");
}

static int Launch(const wchar_t* aumid, const wchar_t* arguments)
{
    IApplicationActivationManager_* manager = nullptr;
    HRESULT hr = CreateAppxExecutionObject(CLSID_ApplicationActivationClient, IID_IApplicationActivationManager_, (void**)&manager);
    if (FAILED(hr))
    {
        wprintf(L"Cannot create ApplicationActivationClient: 0x%08X\n", (unsigned)hr);
        return 1;
    }
    DWORD pid = 0;
    hr = manager->ActivateApplication(aumid, arguments, 0, &pid);
    wprintf(L"ActivateApplication(%s): hr=0x%08X pid=%lu\n", aumid, (unsigned)hr, pid);
    manager->Release();
    return SUCCEEDED(hr) ? 0 : 1;
}

static int GetState(IPackageDebugSettings_* settings, const std::wstring& packageFullName)
{
    int state = PES_UNKNOWN_;
    HRESULT hr = settings->GetPackageExecutionState(packageFullName.c_str(), &state);
    if (FAILED(hr))
    {
        wprintf(L"GetPackageExecutionState: hr=0x%08X\n", (unsigned)hr);
        return -1;
    }
    return state;
}

// Polls the execution state every 100 ms until it is one of the expected states (or the timeout expires).
static int WaitForState(IPackageDebugSettings_* settings, const std::wstring& packageFullName, int expected1, int expected2, DWORD timeoutMs)
{
    int state = PES_UNKNOWN_;
    for (DWORD waited = 0; ; waited += 100)
    {
        state = GetState(settings, packageFullName);
        if (state == expected1 || state == expected2 || state < 0 || waited >= timeoutMs)
        {
            return state;
        }
        Sleep(100);
    }
}

static bool IsRunning(int state)
{
    return state == PES_RUNNING_ || state == PES_SUSPENDING_ || state == PES_SUSPENDED_;
}

static int PackageCommand(const wchar_t* command, const wchar_t* target)
{
    std::wstring packageFullName;
    HRESULT hr = ResolvePackageFullName(target, packageFullName);
    if (FAILED(hr))
    {
        wprintf(L"Cannot find the package of %s: 0x%08X\n", target, (unsigned)hr);
        return 1;
    }
    wprintf(L"Package: %s\n", packageFullName.c_str());

    IPackageDebugSettings_* settings = nullptr;
    hr = CreateAppxExecutionObject(CLSID_PackageDebugSettings_, IID_IPackageDebugSettings_, (void**)&settings);
    if (FAILED(hr))
    {
        wprintf(L"Cannot create PackageDebugSettings: 0x%08X\n", (unsigned)hr);
        return 1;
    }

    int result = 1;
    int state = GetState(settings, packageFullName);
    if (state < 0)
    {
        // error already printed
    }
    else if (_wcsicmp(command, L"/state") == 0)
    {
        wprintf(L"State: %s\n", PackageExecutionStateName(state));
        result = 0;
    }
    else if (!IsRunning(state))
    {
        wprintf(L"State: %s (not running, nothing to do)\n", PackageExecutionStateName(state));
        result = 0;
    }
    else if (_wcsicmp(command, L"/suspend") == 0)
    {
        hr = settings->Suspend(packageFullName.c_str());
        state = WaitForState(settings, packageFullName, PES_SUSPENDED_, PES_TERMINATED_, 10000);
        wprintf(L"Suspend: hr=0x%08X state=%s\n", (unsigned)hr, PackageExecutionStateName(state));
        result = (SUCCEEDED(hr) && state == PES_SUSPENDED_) ? 0 : 1;
    }
    else if (_wcsicmp(command, L"/resume") == 0)
    {
        hr = settings->Resume(packageFullName.c_str());
        state = WaitForState(settings, packageFullName, PES_RUNNING_, PES_TERMINATED_, 10000);
        wprintf(L"Resume: hr=0x%08X state=%s\n", (unsigned)hr, PackageExecutionStateName(state));
        result = (SUCCEEDED(hr) && state == PES_RUNNING_) ? 0 : 1;
    }
    else if (_wcsicmp(command, L"/terminate") == 0)
    {
        hr = settings->TerminateAllProcesses(packageFullName.c_str());
        state = WaitForState(settings, packageFullName, PES_TERMINATED_, PES_UNKNOWN_, 10000);
        wprintf(L"TerminateAllProcesses: hr=0x%08X state=%s\n", (unsigned)hr, PackageExecutionStateName(state));
        result = (SUCCEEDED(hr) && !IsRunning(state)) ? 0 : 1;
    }
    else if (_wcsicmp(command, L"/close") == 0)
    {
        if (state != PES_SUSPENDED_)
        {
            hr = settings->Suspend(packageFullName.c_str());
            state = WaitForState(settings, packageFullName, PES_SUSPENDED_, PES_TERMINATED_, 10000);
            wprintf(L"Suspend: hr=0x%08X state=%s\n", (unsigned)hr, PackageExecutionStateName(state));
        }
        if (FAILED(hr) || state != PES_SUSPENDED_)
        {
            wprintf(L"The application did not reach the suspended state: not terminated\n");
        }
        else
        {
            hr = settings->TerminateAllProcesses(packageFullName.c_str());
            state = WaitForState(settings, packageFullName, PES_TERMINATED_, PES_UNKNOWN_, 10000);
            wprintf(L"TerminateAllProcesses: hr=0x%08X state=%s\n", (unsigned)hr, PackageExecutionStateName(state));
            result = (SUCCEEDED(hr) && !IsRunning(state)) ? 0 : 1;
        }
    }
    else
    {
        Usage();
    }

    settings->Release();
    return result;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2 || (argv[1][0] == L'/' && argc < 3))
    {
        Usage();
        return 1;
    }

    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr))
    {
        wprintf(L"CoInitializeEx failed: 0x%08X\n", (unsigned)hr);
        return 1;
    }

    int result = (argv[1][0] == L'/') ? PackageCommand(argv[1], argv[2]) : Launch(argv[1], argc > 2 ? argv[2] : L"");

    CoUninitialize();
    return result;
}
