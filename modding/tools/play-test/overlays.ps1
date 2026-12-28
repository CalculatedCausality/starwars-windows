$root='C:\Users\mauco\Documents\GitHub\starwars-windows\game\build-tools'; $env:PATH="$root\tc\bin;$root\tc\python;C:\Windows\System32;C:\Windows;C:\Program Files\Git\cmd"
Set-Location "$root\src\psxrecomp"
if(-not (Test-Path recompiler\build\psxrecomp-game.exe)){
 cmake -S recompiler -B recompiler\build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
 cmake --build recompiler\build --target psxrecomp-game -j 8; if($LASTEXITCODE){exit $LASTEXITCODE}}
$files=@(Get-ChildItem C:\Users\mauco\Documents\GitHub\starwars-windows\game\overlay_captures.json.d\*.json)+@(Get-Item C:\Users\mauco\Documents\GitHub\starwars-windows\game\overlay_captures.json -ea 0)
foreach($f in $files){ "== $($f.Name)"; python tools\compile_overlays.py --captures $f.FullName --game-toml C:\Users\mauco\Documents\GitHub\starwars-windows\game\game.toml --recompiler recompiler\build\psxrecomp-game.exe --runtime-include runtime\include --out-dir C:\Users\mauco\Documents\GitHub\starwars-windows\game\cache --gcc "$root\tc\bin\gcc.exe" --cps --jobs 8; "exit $LASTEXITCODE" }
