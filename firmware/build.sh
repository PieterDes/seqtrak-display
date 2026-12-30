#!/bin/bash
# Builds firmware with the Arduino-ESP32 core without the Arduino IDE. usage: build.sh <esp dir> <out dir>
set -e
R=$1; O=$2; S=$(cd "$(dirname "$0")" && pwd)
CORE=$R/esp32-core-3.3.13; SDK=$R/esp32-libs; T=$R/xtensa-esp-elf/bin/xtensa-esp32-elf-
mkdir -p $O
DEF="-DF_CPU=240000000L -DARDUINO=10819 -DARDUINO_ESP32_DEV -DARDUINO_ARCH_ESP32 -DARDUINO_BOARD=\"ESP32_DEV\" -DARDUINO_VARIANT=\"esp32\" -DARDUINO_PARTITION_huge_app -DARDUINO_HOST_OS=\"linux\" -DARDUINO_FQBN=\"esp32\" -DESP32=ESP32 -DCORE_DEBUG_LEVEL=0 -DARDUINO_USB_CDC_ON_BOOT=0 $EXTRA"
INC="@$SDK/flags/defines -I$S/src -iprefix $SDK/include/ @$SDK/flags/includes -I$SDK/dio_qspi/include -I$CORE/cores/esp32 -I$CORE/variants/esp32 -I$CORE/libraries/SPI/src -I$CORE/libraries/Wire/src -I$CORE/libraries/Preferences/src -I$R/gfx/src -I$R/nimble/src"
one() { f=$1; o=$O/$(echo "$f" | sed 's#/#_#g').o
  [ "$o" -nt "$f" ] && [ -z "$FORCE" ] && [[ "$f" != "$S"/* ]] && exit 0
  X=; [[ "$f" == $CORE/cores/* ]] && X=-DARDUINO_CORE_BUILD
  case $f in
   *.c) ${T}gcc -MMD -c @$SDK/flags/c_flags -w -Os $DEF $X $INC "$f" -o "$o";;
   *.S) ${T}gcc -c -x assembler-with-cpp @$SDK/flags/S_flags -w -Os $DEF $X $INC "$f" -o "$o";;
   *) ${T}g++ -MMD -c @$SDK/flags/cpp_flags -w -Os $DEF $X $INC "$f" -o "$o";;
  esac; }
export -f one; export R O S CORE SDK T DEF INC FORCE
{ find $CORE/cores/esp32 $CORE/variants/esp32 -name '*.c' -o -path "$CORE/cores/esp32/*.cpp" -o -path "$CORE/cores/esp32/*.S"
  find $CORE/libraries/SPI/src $CORE/libraries/Wire/src $CORE/libraries/Preferences/src -name '*.cpp'
  find $R/nimble/src -name '*.c' -o -path "$R/nimble/src/*.cpp"
  find $R/gfx/src -name '*.cpp' -o -path "$R/gfx/src/*.c"; ls $S/src/*.cpp; } | sort -u > $O/files
xargs -P 4 -I{} bash -c 'one {}' < $O/files
ls $O/*.o > $O/objs
eval "$(grep '^compiler.c.elf.flags=' $CORE/platform.txt | sed -e 's/^compiler.c.elf.flags=/ELF=(/' -e 's/$/)/' -e "s#{build.path}/{build.project_name}#$O/fw#g" -e "s#{compiler.sdk.path}#$SDK#g" -e 's#{build.memory_type}#dio_qspi#g')"
${T}g++ "${ELF[@]}" -Wl,--start-group @$O/objs @$SDK/flags/ld_libs -Wl,--end-group -Wl,-EL -o $O/fw.elf
P=$R/esptool-linux-amd64/esptool
$P --chip esp32 elf2image --flash-mode dio --flash-freq 40m --flash-size 4MB --elf-sha256-offset 0xb0 -o $O/fw.bin $O/fw.elf >/dev/null
$P --chip esp32 elf2image --flash-mode dio --flash-freq 40m --flash-size 4MB -o $O/boot.bin $SDK/bin/bootloader_dio_40m.elf >/dev/null
python3 $CORE/tools/gen_esp32part.py -q $CORE/tools/partitions/huge_app.csv $O/part.bin
$P --chip esp32 merge-bin --flash-mode dio --flash-freq 40m --flash-size 4MB -o $O/merged.bin 0x1000 $O/boot.bin 0x8000 $O/part.bin 0xe000 $CORE/tools/partitions/boot_app0.bin 0x10000 $O/fw.bin
${T}size $O/fw.elf; ls -l $O/*.bin
