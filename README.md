# Wp81LaunchApp

Starts, suspends, resumes and closes an installed AppX application (Windows Phone 8.1) from a command line: SSH or telnet session.

```
wp81LaunchApp <AUMID> [arguments]                    launch the application
wp81LaunchApp /state     <AUMID|PackageFullName>
wp81LaunchApp /suspend   <AUMID|PackageFullName>     the application receives its Suspending event
wp81LaunchApp /resume    <AUMID|PackageFullName>
wp81LaunchApp /terminate <AUMID|PackageFullName>     terminate without Suspending event
wp81LaunchApp /close     <AUMID|PackageFullName>     suspend, then terminate (clean close)
```

The exit code is 0 when the command succeeds, 1 otherwise. `/close`, `/suspend`, `/resume` and `/terminate` do nothing (exit code 0) when the application isn't running.

Example:

```
> wp81LaunchApp 4eaac987-b40b-4fde-a9d3-b415812ccd74_fkkem3zpb3x42!App
ActivateApplication(4eaac987-b40b-4fde-a9d3-b415812ccd74_fkkem3zpb3x42!App): hr=0x00000000 pid=3748

> wp81LaunchApp /close 4eaac987-b40b-4fde-a9d3-b415812ccd74_fkkem3zpb3x42!App
Package: 4eaac987-b40b-4fde-a9d3-b415812ccd74_1.0.0.0_arm__fkkem3zpb3x42
Suspend: hr=0x00000001 state=suspended
TerminateAllProcesses: hr=0x00000000 state=terminated
```

The AUMID (Application User Model ID) of an installed application is listed by `TH.exe` (without parameters): `<package family name>!<Application Id>`. For a package deployed with `TH.exe <package> -di`, it's `<Identity Name>_<publisher hash>!App`. The other commands also accept the package full name (`<name>_<version>_<arch>__<publisher hash>`).

## Closing an application cleanly

A WinRT application has no "please exit" message. The system closes an application in two steps: it **suspends** it (the application receives its `Suspending` event and saves its state), then it **terminates** the suspended process. This is what `/close` does, like *Suspend and shutdown* in Visual Studio.

`/terminate` alone ends the application without `Suspending` event, like the system does for an application that hangs. `kill <pid>` (from `tlist`) ends the process outside the system's lifecycle management.

## How it works

Both COM classes used are implemented by `C:\Windows\System32\AppXExecutionClient.dll`:
- Launch: `IApplicationActivationManager::ActivateApplication(AUMID, arguments, 0, &pid)` of the `ApplicationActivationClient` class (`{79CEEEBE-BDE0-4C05-9D92-155F78BB7D2B}`). This is the same call as `TestNavigationApi.exe LaunchModernApplication`, but TestNavigationApi first connects to the navigation server endpoint `System\NavigationServer_TestSessionManager`, and that connection fails silently from an SSH session.
- Other commands: `IPackageDebugSettings` (`{F27C3930-8029-4AD1-94E3-3DBA417810C1}`) of the `PackageDebugSettings` class (`{B1AEC16F-2383-4852-B0E9-8F0B1DC66B4D}`): `Suspend`, `Resume`, `TerminateAllProcesses` and `GetPackageExecutionState`. The phone's interface has the same method layout as on Windows 8.1 desktop (`shobjidl.h`), where Visual Studio uses it to suspend, resume and terminate applications.

From an SSH session (the SSH server runs as LocalSystem), `CoCreateInstance` fails with `0x80040154` (class not registered), although both classes are registered in `HKLM\Software\Classes\CLSID`. In that case, the tool loads `AppXExecutionClient.dll` itself and creates the objects through its `DllGetClassObject`.

`IPackageDebugSettings` needs the package full name. The AUMID is converted with `ParseApplicationUserModelId` and `FindPackagesByPackageFamily`, loaded at runtime from `api-ms-win-appmodel-runtime-l1-1-1.dll` (no import library in the Windows Phone SDK). If that fails, the tool looks for the package folder in `C:\Data\Programs\WindowsApps\` and `C:\Data\SharedData\PhoneTools\`. Every installed version of a package keeps its folder there (an update with `TH.exe` doesn't remove the previous one), so the tool takes the folder with the **highest version**: `Suspend` and `TerminateAllProcesses` on the name of an older version do nothing.

## Deployment

- [Install an SSH server on the phone](https://github.com/fredericGette/wp81sshd).
- Copy `wp81LaunchApp.exe` (root of this folder) to the phone, for example:
  ```
  scp wp81LaunchApp.exe user@<phone-ip>:C:/Data/Users/Public/wp81LaunchApp.exe
  ```

## Building

The tool is cross-compiled for ARM32 with clang-cl against the Windows Phone 8.1 SDK. It links only against `mincore.lib`.
Same requirements as the [console applications built with vscode](https://github.com/fredericGette/wp81documentation/tree/main/ConsoleApplicationBuilding/vscode#readme).

```
cd wp81LaunchApp
cmake --preset arm32-windows
cmake --build build
```
