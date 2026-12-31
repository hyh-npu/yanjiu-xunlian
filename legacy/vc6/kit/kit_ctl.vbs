Option Explicit

' kit_ctl.vbs - helper for the MIL-STD-1553 run package (Windows XP WSH).
' Commands:
'   checkport <port> [<port>...]  exit 0 when no local TCP listener uses the ports
'   begin                         fail when nodes tracked from an earlier run are alive
'   start <exe> [args...]         start one exe via WMI and record its PID
'   stop                          stop ONLY the PIDs recorded by this kit
' State file: kit directory\mil1553_kit_pids.txt, lines of "pid|full_exe_path".

Const PID_FILE_NAME = "mil1553_kit_pids.txt"
Const FOR_READING = 1
Const FOR_APPENDING = 8

Dim g_fso
Set g_fso = CreateObject("Scripting.FileSystemObject")

Dim g_args
Set g_args = WScript.Arguments

Dim g_cmd
If g_args.Count < 1 Then
    Usage
End If
g_cmd = LCase(CStr(g_args(0)))

If g_cmd = "checkport" Then
    CmdCheckPort
ElseIf g_cmd = "begin" Then
    CmdBegin
ElseIf g_cmd = "start" Then
    CmdStart
ElseIf g_cmd = "stop" Then
    CmdStop
Else
    Usage
End If

Sub Usage()
    WScript.Echo "Usage: cscript //nologo kit_ctl.vbs checkport <port>... | begin | start <exe> [args...] | stop"
    WScript.Quit 2
End Sub

Function PidFilePath()
    Dim tempFolder
    Set tempFolder = g_fso.GetFolder(g_fso.GetParentFolderName(WScript.ScriptFullName))
    PidFilePath = g_fso.BuildPath(tempFolder.Path, PID_FILE_NAME)
End Function

Function NetstatPath()
    Dim shell, rootDir
    Set shell = CreateObject("WScript.Shell")
    rootDir = shell.ExpandEnvironmentStrings("%SystemRoot%")
    NetstatPath = g_fso.BuildPath(g_fso.BuildPath(rootDir, "System32"), "netstat.exe")
End Function

Function EndsWith(text, suffix)
    Dim n, m
    EndsWith = False
    n = Len(text)
    m = Len(suffix)
    If n >= m Then
        If LCase(Right(text, m)) = LCase(suffix) Then
            EndsWith = True
        End If
    End If
End Function

Function NetstatHasListener(lines, portText)
    Dim i, line, re, parts
    Set re = New RegExp
    re.Global = True
    re.Pattern = " +"
    NetstatHasListener = False
    For i = 0 To UBound(lines)
        line = Trim(lines(i))
        If Len(line) > 0 Then
            parts = Split(re.Replace(line, " "), " ")
            If UBound(parts) >= 2 Then
                If UCase(parts(0)) = "TCP" Then
                    If EndsWith(parts(1), ":" & portText) And EndsWith(parts(2), ":0") Then
                        NetstatHasListener = True
                        Exit Function
                    End If
                End If
            End If
        End If
    Next
End Function

Sub CmdCheckPort()
    Dim i, portText, netstat, shell, exec, output, lines, conflicts

    If g_args.Count < 2 Then Usage
    For i = 1 To g_args.Count - 1
        portText = Trim(CStr(g_args(i)))
        If Not IsNumeric(portText) Then
            WScript.Echo "ERROR: invalid port: " & portText
            WScript.Quit 2
        End If
    Next

    netstat = NetstatPath()
    If Not g_fso.FileExists(netstat) Then
        WScript.Echo "ERROR: netstat.exe not found: " & netstat
        WScript.Quit 2
    End If

    On Error Resume Next
    Set shell = CreateObject("WScript.Shell")
    Set exec = shell.Exec("""" & netstat & """ -an")
    If Err.Number <> 0 Then
        WScript.Echo "ERROR: cannot run netstat: " & Err.Description
        WScript.Quit 2
    End If
    On Error GoTo 0
    output = exec.StdOut.ReadAll
    lines = Split(Replace(output, vbCrLf, vbLf), vbLf)

    conflicts = 0
    For i = 1 To g_args.Count - 1
        portText = Trim(CStr(g_args(i)))
        If NetstatHasListener(lines, portText) Then
            WScript.Echo "ERROR: TCP port " & portText & " is already in use. Stop the program using it first."
            conflicts = conflicts + 1
        End If
    Next
    If conflicts > 0 Then
        WScript.Quit 1
    End If
    WScript.Echo "Port check OK: TCP port(s) free."
    WScript.Quit 0
End Sub

Function ReadTracked(path)
    Dim dict, ts, line
    Set dict = CreateObject("Scripting.Dictionary")
    Set ReadTracked = dict
    If Not g_fso.FileExists(path) Then
        Exit Function
    End If
    On Error Resume Next
    Set ts = g_fso.OpenTextFile(path, FOR_READING, False)
    If Err.Number <> 0 Then
        Err.Clear
        Exit Function
    End If
    Do While Not ts.AtEndOfStream
        line = Trim(ts.ReadLine)
        If Len(line) > 0 Then
            If Not dict.Exists(line) Then
                dict.Add line, True
            End If
        End If
    Loop
    ts.Close
    On Error GoTo 0
End Function

Function SameExePath(pathA, pathB)
    Dim aFile, bFile
    SameExePath = False
    If Len(pathA) = 0 Or Len(pathB) = 0 Then
        Exit Function
    End If
    If LCase(pathA) = LCase(pathB) Then
        SameExePath = True
        Exit Function
    End If
    On Error Resume Next
    If g_fso.FileExists(pathA) And g_fso.FileExists(pathB) Then
        Set aFile = g_fso.GetFile(pathA)
        Set bFile = g_fso.GetFile(pathB)
        If Err.Number = 0 Then
            If LCase(aFile.ShortPath) = LCase(bFile.ShortPath) Then
                SameExePath = True
            End If
        End If
    End If
    Err.Clear
    On Error GoTo 0
End Function

Function FindTrackedProcess(pidValue, exePath)
    Dim wmi, procs, proc, actual
    Set FindTrackedProcess = Nothing
    On Error Resume Next
    Set wmi = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2")
    If Err.Number <> 0 Then
        Err.Clear
        Exit Function
    End If
    Set procs = wmi.ExecQuery("SELECT * FROM Win32_Process WHERE ProcessId = " & CStr(CLng(pidValue)))
    If Err.Number <> 0 Then
        Err.Clear
        Exit Function
    End If
    For Each proc In procs
        actual = ""
        actual = proc.ExecutablePath
        If Err.Number <> 0 Then
            Err.Clear
            actual = ""
        End If
        If Len(actual) > 0 Then
            If SameExePath(actual, exePath) Then
                Set FindTrackedProcess = proc
                Exit Function
            End If
        End If
    Next
    On Error GoTo 0
End Function

Function WaitTrackedGone(pidValue, exePath)
    Dim i, proc
    For i = 1 To 20
        Set proc = FindTrackedProcess(CLng(pidValue), exePath)
        If proc Is Nothing Then
            WaitTrackedGone = True
            Exit Function
        End If
        WScript.Sleep 100
    Next
    WaitTrackedGone = False
End Function

Function StopTrackedProcess(pidValue, exePath)
    Dim proc, rc
    StopTrackedProcess = -1
    If LCase(g_fso.GetParentFolderName(exePath)) <> LCase(g_fso.GetParentFolderName(WScript.ScriptFullName)) Then Exit Function
    Select Case LCase(g_fso.GetFileName(exePath))
    Case "adc_node.exe","ins_node.exe","mc_node.exe","bc_node.exe","mfd_node.exe","sim_bus.exe","nav_view.exe"
    Case Else
        Exit Function
    End Select
    Set proc = FindTrackedProcess(CLng(pidValue), exePath)
    If proc Is Nothing Then
        StopTrackedProcess = 0
        Exit Function
    End If
    On Error Resume Next
    rc = proc.Terminate()
    If Err.Number <> 0 Then
        Err.Clear
        On Error GoTo 0
        Exit Function
    End If
    On Error GoTo 0
    If rc <> 0 Then
        Exit Function
    End If
    If WaitTrackedGone(CLng(pidValue), exePath) Then
        StopTrackedProcess = 1
    Else
        StopTrackedProcess = -1
    End If
End Function

Sub CmdBegin()
    Dim path, tracked, line, parts, pidText, exePath, proc, live

    path = PidFilePath()
    Set tracked = ReadTracked(path)
    live = 0
    For Each line In tracked.Keys
        parts = Split(line, "|", 2)
        If UBound(parts) = 1 Then
            pidText = Trim(parts(0))
            exePath = Trim(parts(1))
            If IsNumeric(pidText) Then
                Set proc = FindTrackedProcess(CLng(pidText), exePath)
                If Not (proc Is Nothing) Then
                    WScript.Echo "ERROR: nodes from a previous run are still running (pid " & pidText & ", " & g_fso.GetFileName(exePath) & ")."
                    live = live + 1
                End If
            End If
        End If
    Next
    If live > 0 Then
        WScript.Echo "Run stop.bat first, or close those nodes, then start again."
        WScript.Quit 1
    End If
    On Error Resume Next
    If g_fso.FileExists(path) Then
        g_fso.DeleteFile path, True
    End If
    If Err.Number <> 0 Then
        WScript.Echo "ERROR: cannot remove stale state file " & path & ": " & Err.Description
        WScript.Quit 2
    End If
    On Error GoTo 0
    WScript.Quit 0
End Sub

Function QuoteArg(value)
    If InStr(value, " ") > 0 Or InStr(value, vbTab) > 0 Then
        QuoteArg = """" & value & """"
    Else
        QuoteArg = value
    End If
End Function

Sub CmdStart()
    Dim exePath, i, cmdLine, currentDir, wmi, startupClass, startupCfg
    Dim processClass, rc, newPid, path, ts, stopResult

    If g_args.Count < 2 Then Usage
    exePath = g_fso.GetAbsolutePathName(CStr(g_args(1)))
    If Not g_fso.FileExists(exePath) Then
        WScript.Echo "ERROR: executable not found: " & exePath
        WScript.Quit 1
    End If
    exePath = g_fso.GetFile(exePath).Path
    currentDir = g_fso.GetParentFolderName(exePath)

    cmdLine = QuoteArg(exePath)
    For i = 2 To g_args.Count - 1
        cmdLine = cmdLine & " " & QuoteArg(CStr(g_args(i)))
    Next

    newPid = 0
    rc = -1
    On Error Resume Next
    Set wmi = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2")
    If Err.Number <> 0 Then
        WScript.Echo "ERROR: cannot connect to WMI: " & Err.Description
        WScript.Quit 1
    End If
    Set startupClass = wmi.Get("Win32_ProcessStartup")
    Set startupCfg = startupClass.SpawnInstance_
    startupCfg.ShowWindow = 7
    If LCase(g_fso.GetFileName(exePath)) = "nav_view.exe" Then startupCfg.ShowWindow = 1
    Set processClass = wmi.Get("Win32_Process")
    rc = processClass.Create(cmdLine, currentDir, startupCfg, newPid)
    If Err.Number <> 0 Then
        WScript.Echo "ERROR: failed to start " & g_fso.GetFileName(exePath) & ": " & Err.Description
        WScript.Quit 1
    End If
    On Error GoTo 0

    If rc <> 0 Or newPid = 0 Then
        WScript.Echo "ERROR: failed to start " & g_fso.GetFileName(exePath) & " (WMI code " & rc & ")"
        WScript.Quit 1
    End If

    path = PidFilePath()
    On Error Resume Next
    Set ts = g_fso.OpenTextFile(path, FOR_APPENDING, True)
    If Err.Number <> 0 Then
        WScript.Echo "ERROR: " & g_fso.GetFileName(exePath) & " started (pid " & newPid & ") but state file write failed: " & Err.Description
        Err.Clear
        On Error GoTo 0
        stopResult = StopTrackedProcess(newPid, exePath)
        WScript.Quit 1
    End If
    ts.WriteLine CStr(newPid) & "|" & exePath
    ts.Close
    On Error GoTo 0

    WScript.Echo "started " & g_fso.GetFileName(exePath) & " (pid " & newPid & ")"
    WScript.Quit 0
End Sub

Sub WriteTracked(path, dict)
    Dim ts, key
    On Error Resume Next
    Set ts = g_fso.CreateTextFile(path, True)
    If Err.Number <> 0 Then
        WScript.Echo "WARNING: cannot update state file " & path & ": " & Err.Description
        Err.Clear
        On Error GoTo 0
        Exit Sub
    End If
    For Each key In dict.Keys
        ts.WriteLine key
    Next
    ts.Close
    On Error GoTo 0
End Sub

Sub CmdStop()
    Dim path, tracked, line, parts, pidText, exePath, failed, result
    Dim remaining

    path = PidFilePath()
    If Not g_fso.FileExists(path) Then
        WScript.Echo "No tracked nodes from run.bat were found."
        WScript.Quit 0
    End If
    Set tracked = ReadTracked(path)
    Set remaining = CreateObject("Scripting.Dictionary")
    failed = 0

    For Each line In tracked.Keys
        parts = Split(line, "|", 2)
        If UBound(parts) = 1 Then
            pidText = Trim(parts(0))
            exePath = Trim(parts(1))
            If IsNumeric(pidText) Then
                result = StopTrackedProcess(CLng(pidText), exePath)
                If result = 1 Then
                    WScript.Echo "stopped " & g_fso.GetFileName(exePath) & " (pid " & pidText & ")"
                ElseIf result <> 0 Then
                    WScript.Echo "WARNING: could not stop " & g_fso.GetFileName(exePath) & " (pid " & pidText & ")"
                    If Not remaining.Exists(line) Then
                        remaining.Add line, True
                    End If
                    failed = failed + 1
                End If
            End If
        End If
    Next

    If failed > 0 Then
        WriteTracked path, remaining
        WScript.Quit 1
    End If

    On Error Resume Next
    g_fso.DeleteFile path, True
    Err.Clear
    On Error GoTo 0
    WScript.Echo "All nodes started by this run have been stopped."
    WScript.Quit 0
End Sub
