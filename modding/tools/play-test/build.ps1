param([string]$Dir='build-test',[string]$Debug='ON')
$ErrorActionPreference='Continue'
$root='C:\Users\mauco\Documents\GitHub\starwars-windows\game\build-tools'
(Get-Process -Id $PID).PriorityClass='BelowNormal'
$env:PATH="$root\tc\bin;$root\tc\python;C:\Windows\System32;C:\Windows;C:\Program Files\Git\cmd"
$env:PSXRECOMP_TOOLCHAIN_DIR="$root\tc"
New-Item -ItemType Directory -Force "$root\src\plugins" | Out-Null
Copy-Item C:\Users\mauco\Documents\GitHub\starwars-windows\modding\plugins\*.c "$root\src\plugins\" -Force
Set-Location "$root\src"
cmake -S . -B "$root\$Dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DCMAKE_PREFIX_PATH=$root/tc/deps" "-DPSX_DEBUG_TOOLS=$Debug"
if($LASTEXITCODE){exit $LASTEXITCODE}
if($env:CONFIG_ONLY){exit 0}
cmake --build "$root\$Dir" --target psx-runtime -j 8
exit $LASTEXITCODE
