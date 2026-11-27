#pragma once

#include <windows.h>
#include <objbase.h>
#include <string>

// COM classes implemented by C:\Windows\System32\AppXExecutionClient.dll (Windows Phone 8.1).

// ApplicationActivationClient (phone CLSID, from TestNavigationApi.exe)
static const CLSID CLSID_ApplicationActivationClient =
    { 0x79CEEEBE, 0xBDE0, 0x4C05, { 0x9D, 0x92, 0x15, 0x5F, 0x78, 0xBB, 0x7D, 0x2B } };
static const IID IID_IApplicationActivationManager_ =
    { 0x2E941141, 0x7F97, 0x4756, { 0xBA, 0x1D, 0x9D, 0xEC, 0xDE, 0x89, 0x4A, 0x3D } };

// PackageDebugSettings: same CLSID, IID and method layout as on desktop (shobjidl.h).
static const CLSID CLSID_PackageDebugSettings_ =
    { 0xB1AEC16F, 0x2383, 0x4852, { 0xB0, 0xE9, 0x8F, 0x0B, 0x1D, 0xC6, 0x6B, 0x4D } };
static const IID IID_IPackageDebugSettings_ =
    { 0xF27C3930, 0x8029, 0x4AD1, { 0x94, 0xE3, 0x3D, 0xBA, 0x41, 0x78, 0x10, 0xC1 } };

struct IApplicationActivationManager_ : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE ActivateApplication(LPCWSTR appUserModelId, LPCWSTR arguments, int options, DWORD* processId) = 0;
};

enum PackageExecutionState_
{
    PES_UNKNOWN_ = 0,
    PES_RUNNING_ = 1,
    PES_SUSPENDING_ = 2,
    PES_SUSPENDED_ = 3,
    PES_TERMINATED_ = 4,
};

struct IPackageDebugSettings_ : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE EnableDebugging(LPCWSTR packageFullName, LPCWSTR debuggerCommandLine, LPWSTR environment) = 0;
    virtual HRESULT STDMETHODCALLTYPE DisableDebugging(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE Suspend(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE Resume(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE TerminateAllProcesses(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetTargetSessionId(ULONG sessionId) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnumerateBackgroundTasks(LPCWSTR packageFullName, ULONG* taskCount, const GUID** taskIds, LPCWSTR** taskNames) = 0;
    virtual HRESULT STDMETHODCALLTYPE ActivateBackgroundTask(const GUID* taskId) = 0;
    virtual HRESULT STDMETHODCALLTYPE StartServicing(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE StopServicing(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE StartSessionRedirection(LPCWSTR packageFullName, ULONG sessionId) = 0;
    virtual HRESULT STDMETHODCALLTYPE StopSessionRedirection(LPCWSTR packageFullName) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPackageExecutionState(LPCWSTR packageFullName, int* packageExecutionState) = 0;
    virtual HRESULT STDMETHODCALLTYPE RegisterForPackageStateChanges(LPCWSTR packageFullName, IUnknown* notification, DWORD* cookie) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterForPackageStateChanges(DWORD cookie) = 0;
};

// Creates a COM object of AppXExecutionClient.dll. Tries CoCreateInstance first; from an SSH session (LocalSystem) it fails
// with 0x80040154 although the class is registered, so it then loads the DLL and uses its DllGetClassObject.
HRESULT CreateAppxExecutionObject(REFCLSID clsid, REFIID iid, void** object);

// Accepts a package full name, or an AUMID ("<PackageFamilyName>!<AppId>") resolved to the full name of the installed package.
HRESULT ResolvePackageFullName(const wchar_t* aumidOrFullName, std::wstring& packageFullName);

const wchar_t* PackageExecutionStateName(int state);
