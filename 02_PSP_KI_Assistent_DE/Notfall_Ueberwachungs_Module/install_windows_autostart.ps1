$TaskName = "PSP_PC_CoPilot_Master"
$ScriptPath = Join-Path $PSScriptRoot "10_master_copilot_orchestrator.py"
$Action = New-ScheduledTaskAction -Execute "pythonw.exe" -Argument "`"$ScriptPath`""
$Trigger = New-ScheduledTaskTrigger -AtStartup
$Settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -RestartCount 999 -RestartInterval (New-TimeSpan -Minutes 1)
Register-ScheduledTask -TaskName $TaskName -Action $Action -Trigger $Trigger -Settings $Settings -Force
Write-Host "Autostart-Dienst '$TaskName' erfolgreich registriert!"
