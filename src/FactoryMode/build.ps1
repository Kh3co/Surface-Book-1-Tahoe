$ErrorActionPreference='Stop'
$inc="$env:EDK2_INCLUDE"
$zig="$env:ZIG"
& $zig clang -target x86_64-windows-msvc -fshort-wchar -fno-stack-protector -ffreestanding -mno-red-zone -fno-builtin -Wall -Wextra -Werror -Os -I $inc -I "$inc\X64" -I "${env:OC_INCLUDE}/Apple" -I "${env:OC_INCLUDE}/Generic" -c SB1Factory.c -o SB1Factory.obj
if($LASTEXITCODE){throw "compile"}
& $zig lld-link /nodefaultlib /base:0 /subsystem:efi_application /entry:efi_main /machine:x64 /out:SB1Factory.efi SB1Factory.obj
if($LASTEXITCODE){throw "link"}





& $zig clang -target x86_64-windows-msvc -fshort-wchar -fno-stack-protector -ffreestanding -mno-red-zone -fno-builtin -Wall -Wextra -Werror -Os -I $inc -I "$inc\X64" -DSB1_AUTO -c SB1Factory.c -o SB1FactoryAuto.obj
if($LASTEXITCODE){throw "compile"}
& $zig lld-link /nodefaultlib /base:0 /subsystem:efi_boot_service_driver /entry:efi_main /machine:x64 /out:SB1FactoryAuto.efi SB1FactoryAuto.obj
if($LASTEXITCODE){throw "link"}





