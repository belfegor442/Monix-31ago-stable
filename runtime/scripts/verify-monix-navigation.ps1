
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$root=[System.Windows.Automation.AutomationElement]::RootElement
$window=$root.FindFirst([System.Windows.Automation.TreeScope]::Children,
 (New-Object System.Windows.Automation.PropertyCondition(
  [System.Windows.Automation.AutomationElement]::NameProperty,"Monix")))
if($null -eq $window){throw "Monix window not found"}
$targets=@("F1  SYSTEM","F2  HARDWARE","F3  TASKS","F4  TRACE","F5  JOURNAL","F6  EVENTS","F7  NETWORK","F8  SETUP")
foreach($target in $targets){
  $buttons=$window.FindAll([System.Windows.Automation.TreeScope]::Descendants,
   (New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
    [System.Windows.Automation.ControlType]::Button)))
  $button=$null
  foreach($candidate in $buttons){
    if($candidate.Current.Name -like ("*"+$target+"*")){$button=$candidate;break}
  }
  if($null -eq $button){throw "Missing navigation button: $target"}
  $button.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
  Start-Sleep -Milliseconds 350
  $buttons=$window.FindAll([System.Windows.Automation.TreeScope]::Descendants,
   (New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
    [System.Windows.Automation.ControlType]::Button)))
  $selected=$false
  foreach($candidate in $buttons){
    if($candidate.Current.Name -like ("*> "+$target+"*")){$selected=$true;break}
  }
  if(-not $selected){throw "Navigation did not select $target"}
  Write-Output ("PASS "+$target)
}
$buttons=$window.FindAll([System.Windows.Automation.TreeScope]::Descendants,
 (New-Object System.Windows.Automation.PropertyCondition(
  [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
  [System.Windows.Automation.ControlType]::Button)))
foreach($theme in @("CRT CLASSIC / ORIGINAL","VECTORSCOPE / INSTRUMENT","CRT TERMINAL / ACTIVE THEME")){
  $found=$false
  foreach($candidate in $buttons){if($candidate.Current.Name -like ("*"+$theme+"*")){$found=$true;break}}
  if($found){Write-Output ("PASS THEME OPTION "+$theme)}
  else{Write-Output ("THEME OPTION NOT IN CURRENT VIEW "+$theme)}
}
$first=$null
foreach($candidate in $buttons){if($candidate.Current.Name -like "*F1  SYSTEM*"){$first=$candidate;break}}
if($first){$first.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
$p=Get-Process Monix -ErrorAction Stop | Where-Object {$_.Path -eq "D:\North Assembly\Monix\runtime\build\wpf\Monix.exe"} | Select-Object -First 1
if(-not $p.Responding){throw "Monix stopped responding"}
Write-Output ("PASS APP RESPONDING PID="+$p.Id)
$helper=Get-CimInstance Win32_Process -Filter "Name='Monix.Hw.exe'" | Where-Object {$_.ParentProcessId -eq $p.Id} | Select-Object -First 1
if(-not $helper){throw "Hardware helper process missing"}
Write-Output ("PASS HARDWARE HELPER PID="+$helper.ProcessId)
