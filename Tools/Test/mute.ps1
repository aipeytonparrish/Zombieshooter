# Mutes one program in Windows' own mixer (a test that records its sound need not play it out loud). The recording is taken before this.
# Windows REMEMBERS a program's mute for its next start, so it is taken off again after -For seconds: the test must still be running then.
#   Tools\Test\mute.ps1 -Name UnrealEditor -For 200 [-Wait 60]   (waits for a process of that name whose command line has -ZSNoSave)
param([string]$Name = 'UnrealEditor', [int]$For = 60, [int]$Wait = 60)
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
[ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class MMDeviceEnumerator {}
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("A95664D2-9614-4F35-A746-DE8DB63617E6")] interface IMMDeviceEnumerator { int N0(); [PreserveSig] int GetDefaultAudioEndpoint(int flow, int role, out IMMDevice dev); }
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("D666063F-1587-4E43-81F1-B948E807363F")] interface IMMDevice { [PreserveSig] int Activate(ref Guid iid, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); }
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F")] interface IAudioSessionManager2 { int N0(); int N1(); [PreserveSig] int GetSessionEnumerator(out IAudioSessionEnumerator e); }
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8")] interface IAudioSessionEnumerator { [PreserveSig] int GetCount(out int n); [PreserveSig] int GetSession(int i, [MarshalAs(UnmanagedType.IUnknown)] out object s); }
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("bfb7ff88-7239-4fc9-8fa2-07c950be9c6d")] interface IAudioSessionControl2 { int N0(); int N1(); int N2(); int N3(); int N4(); int N5(); int N6(); int N7(); int N8(); int N9(); int N10(); [PreserveSig] int GetProcessId(out uint pid); }
[InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8")] interface ISimpleAudioVolume { int N0(); int N1(); [PreserveSig] int SetMute(bool m, ref Guid ctx); }
public static class ZSMute { public static bool Do(uint pid, bool on) {
  IMMDevice d; ((IMMDeviceEnumerator)new MMDeviceEnumerator()).GetDefaultAudioEndpoint(0, 1, out d); object o; Guid g = typeof(IAudioSessionManager2).GUID; d.Activate(ref g, 23, IntPtr.Zero, out o);
  IAudioSessionEnumerator e; ((IAudioSessionManager2)o).GetSessionEnumerator(out e); int n; e.GetCount(out n); bool hit = false;
  for (int i = 0; i < n; i++) { object s; e.GetSession(i, out s); uint p; ((IAudioSessionControl2)s).GetProcessId(out p); if (p == pid) { Guid c = Guid.Empty; ((ISimpleAudioVolume)s).SetMute(on, ref c); hit = true; } } return hit; } }
'@
$End = (Get-Date).AddSeconds($Wait)
while ((Get-Date) -lt $End) {
    $P = Get-CimInstance Win32_Process -Filter "Name like '$Name%'" | Where-Object { $_.CommandLine -match '-ZSNoSave' } | Select-Object -First 1
    if ($P -and [ZSMute]::Do([uint32]$P.ProcessId, $true)) {
        Write-Output "muted $($P.ProcessId)"
        $Off = (Get-Date).AddSeconds($For)
        while ((Get-Date) -lt $Off -and (Get-Process -Id $P.ProcessId -ErrorAction SilentlyContinue)) { Start-Sleep -Milliseconds 500 }
        if ([ZSMute]::Do([uint32]$P.ProcessId, $false)) { Write-Output 'sound back on'; exit 0 }
        Write-Output 'IT CLOSED WHILE MUTED: start it once more and run this with -For 1'; exit 2
    }
    Start-Sleep -Milliseconds 250
}
Write-Output 'found nothing to mute'; exit 1
