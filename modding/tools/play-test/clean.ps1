param([string]$slot,[string]$mode='--hidden-window')
$r='C:\Users\mauco\Documents\GitHub\starwars-windows\game'; $env:PSX_EXIT_AFTER_MS='40000'; $env:PSX_FRAME_REPORT_MS='4000'; $env:PSX_LOAD_SLOT=$slot; $env:SDL_AUDIO_DRIVER='dummy'
$p=Start-Process "$r\Star_Wars_Episode_I__The_Phantom_Menace_Recompiled.exe" -ArgumentList '--no-launcher',$mode,'--memcard-dir',"$r\test\saves" -WorkingDirectory $r -PassThru -WindowStyle Hidden -RedirectStandardOutput "$r\test\clean.out" -RedirectStandardError "$r\test\clean.err"
$null=$p.Handle; if($env:PCORES){$p.ProcessorAffinity=[IntPtr]0xFFF; $p.PriorityClass="AboveNormal"}; if(-not $p.WaitForExit(70000)){$p.Kill();'KILLED'}else{"exit $($p.ExitCode)"}
