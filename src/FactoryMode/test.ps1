$ErrorActionPreference='Stop'
$inc="$env:EDK2_INCLUDE"
$zig="$env:ZIG"
& $zig clang -target x86_64-windows-msvc -fshort-wchar -fno-stack-protector -ffreestanding -fno-builtin -Os -I $inc -I "$inc\X64" -I "${env:OC_INCLUDE}/Apple" -I "${env:OC_INCLUDE}/Generic" -c tests.c -o tests.obj
if($LASTEXITCODE){throw "compile"}
& $zig lld-link /nodefaultlib /subsystem:console /entry:mainCRTStartup /machine:x64 /out:tests.exe tests.obj
if($LASTEXITCODE){throw "link"}
& .\tests.exe
if($LASTEXITCODE){throw "test failed at line $LASTEXITCODE"}
"PASS menu, keyboard, touch, boot, EC and ESP simulations"



