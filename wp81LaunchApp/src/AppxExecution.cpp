#include "AppxExecution.h"

#include <stdio.h>
#include <vector>

// Exported by mincore.lib but hidden by the WINAPI_FAMILY_PHONE_APP partition.
extern "C" __declspec(dllimport) HMODULE WINAPI LoadLibraryExW(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags);

// appmodel.h (desktop partition only); no import library in the phone SDK: loaded from the API set at runtime.
typedef LONG (WINAPI *PFN_ParseApplicationUserModelId)(PCWSTR appUserModelId, UINT32* packageFamilyNameLength, PWSTR packageFamilyName,
                                                       UINT32* packageRelativeApplicationIdLength, PWSTR packageRelativeApplicationId);
typedef LONG (WINAPI *PFN_FindPackagesByPackageFamily)(PCWSTR packageFamilyName, UINT32 packageFilters, UINT32* count, PWSTR* packageFullNames,
                                                       UINT32* bufferLength, WCHAR* buffer, UINT32* packageProperties);
static const UINT32 PACKAGE_FILTER_HEAD_ = 0x00000010;
static const UINT32 PACKAGE_FILTER_DIRECT_ = 0x00000020;

HRESULT CreateAppxExecutionObject(REFCLSID clsid, REFIID iid, void** object)
{
    *object = nullptr;
    HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, object);
    if (SUCCEEDED(hr))
    {
        return hr;
    }

    // Bypass the COM registry lookup: load the in-proc server ourselves (the module stays loaded).
    HMODULE dll = LoadLibraryExW(L"C:\\Windows\\System32\\AppXExecutionClient.dll", nullptr, 0);
    if (dll == nullptr)
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    typedef HRESULT (STDAPICALLTYPE *PFN_DllGetClassObject)(REFCLSID, REFIID, void**);
    PFN_DllGetClassObject getClassObject = (PFN_DllGetClassObject)GetProcAddress(dll, "DllGetClassObject");
    if (getClassObject == nullptr)
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    IClassFactory* factory = nullptr;
    hr = getClassObject(clsid, IID_IClassFactory, (void**)&factory);
    if (SUCCEEDED(hr))
    {
        hr = factory->CreateInstance(nullptr, iid, object);
        factory->Release();
    }
    return hr;
}

// Version "a.b.c.d" of a package folder name "<name>_<version>_...", as one comparable number (16 bits per part).
static unsigned long long FolderVersion(const wchar_t* folder)
{
    const wchar_t* p = wcschr(folder, L'_');
    unsigned long long version = 0;
    for (int i = 0; i < 4 && p != nullptr; i++)
    {
        version = (version << 16) | (wcstoul(p + 1, nullptr, 10) & 0xFFFF);
        p = wcschr(p + 1, i < 3 ? L'.' : L'_');
    }
    return version;
}

// Fallback: find the package folder "<name>_<version>_<arch>_<resourceId>_<publisherHash>" of a package family "<name>_<publisherHash>".
// Every installed version of a package leaves its folder (TH.exe updates don't remove the previous ones): the installed
// package is the one with the highest version. Suspend/Terminate on an older name do nothing.
static bool FindPackageFolder(const std::wstring& familyName, std::wstring& packageFullName)
{
    size_t underscore = familyName.rfind(L'_');
    if (underscore == std::wstring::npos)
    {
        return false;
    }
    std::wstring name = familyName.substr(0, underscore);
    std::wstring publisherHash = familyName.substr(underscore + 1);

    bool found = false;
    unsigned long long bestVersion = 0;
    const wchar_t* roots[] = { L"C:\\Data\\Programs\\WindowsApps\\", L"C:\\Data\\SharedData\\PhoneTools\\" };
    for (const wchar_t* root : roots)
    {
        std::wstring pattern = std::wstring(root) + name + L"_*__" + publisherHash;
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchLimitToDirectories, nullptr, 0);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                unsigned long long version = FolderVersion(data.cFileName);
                if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (!found || version > bestVersion))
                {
                    packageFullName = data.cFileName;
                    bestVersion = version;
                    found = true;
                }
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
    }
    return found;
}

HRESULT ResolvePackageFullName(const wchar_t* aumidOrFullName, std::wstring& packageFullName)
{
    const wchar_t* bang = wcschr(aumidOrFullName, L'!');
    if (bang == nullptr)
    {
        packageFullName = aumidOrFullName;
        return S_OK;
    }
    std::wstring familyName(aumidOrFullName, bang - aumidOrFullName);

    HMODULE appmodel = LoadLibraryExW(L"api-ms-win-appmodel-runtime-l1-1-1.dll", nullptr, 0);
    PFN_ParseApplicationUserModelId parseAumid = appmodel ? (PFN_ParseApplicationUserModelId)GetProcAddress(appmodel, "ParseApplicationUserModelId") : nullptr;
    PFN_FindPackagesByPackageFamily findPackages = appmodel ? (PFN_FindPackagesByPackageFamily)GetProcAddress(appmodel, "FindPackagesByPackageFamily") : nullptr;

    if (parseAumid != nullptr)
    {
        wchar_t family[256];
        wchar_t appId[256];
        UINT32 familyLength = ARRAYSIZE(family);
        UINT32 appIdLength = ARRAYSIZE(appId);
        if (parseAumid(aumidOrFullName, &familyLength, family, &appIdLength, appId) == ERROR_SUCCESS)
        {
            familyName = family;
        }
    }

    if (findPackages != nullptr)
    {
        UINT32 count = 0;
        UINT32 bufferLength = 0;
        LONG rc = findPackages(familyName.c_str(), PACKAGE_FILTER_HEAD_ | PACKAGE_FILTER_DIRECT_, &count, nullptr, &bufferLength, nullptr, nullptr);
        if (rc == ERROR_INSUFFICIENT_BUFFER && count > 0)
        {
            std::vector<PWSTR> names(count);
            std::vector<WCHAR> buffer(bufferLength);
            rc = findPackages(familyName.c_str(), PACKAGE_FILTER_HEAD_ | PACKAGE_FILTER_DIRECT_, &count, names.data(), &bufferLength, buffer.data(), nullptr);
            if (rc == ERROR_SUCCESS && count > 0)
            {
                packageFullName = names[0];
                return S_OK;
            }
        }
    }

    if (FindPackageFolder(familyName, packageFullName))
    {
        return S_OK;
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

const wchar_t* PackageExecutionStateName(int state)
{
    switch (state)
    {
    case PES_UNKNOWN_: return L"unknown";
    case PES_RUNNING_: return L"running";
    case PES_SUSPENDING_: return L"suspending";
    case PES_SUSPENDED_: return L"suspended";
    case PES_TERMINATED_: return L"terminated";
    default: return L"?";
    }
}
