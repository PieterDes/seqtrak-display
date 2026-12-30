#!/bin/bash
# Downloads the tools and libraries that build.sh needs (Linux x86-64, about 1 GB). usage: setup.sh <esp dir>
set -e
mkdir -p "$1"; cd "$1"
get() { curl -fL --retry 3 -o "$2" "$1/$2"; echo "$3  $2" | sha256sum -c -; }
get https://github.com/espressif/crosstool-NG/releases/download/esp-14.4.0_20261030 xtensa-esp-elf-14.4.0_20261030-x86_64-linux-gnu.tar.gz d7b9ee77762856423645c17a72d83d6cb143ae3c33ccc921138e9cd4cb69dd8c
get https://github.com/espressif/esp32-arduino-lib-builder/releases/download/idf-release_v5.5 esp32-arduino-libs-idf-release_v5.5-a45de8cc-v1.zip dafe15181422c5b77a5a0ed2614255ace0c6b9d1971f81c163a048d824767d2a
get https://github.com/espressif/esptool/releases/download/v5.3.1 esptool-v5.3.1-linux-amd64.tar.gz e9cc641f8e4a0b644b52836d7a6b59f3c6d3261213c5ccc41f8f3c3035d06aa4
tar xzf xtensa-esp-elf-*.tar.gz; tar xzf esptool-*.tar.gz; unzip -q esp32-arduino-libs-*.zip 'esp32-arduino-libs/esp32/*'
mv esp32-arduino-libs/esp32 esp32-libs
git clone -q --depth 1 -b 3.3.13 https://github.com/espressif/arduino-esp32 esp32-core-3.3.13
git clone -q --depth 1 -b 1.3.2 https://github.com/lovyan03/LovyanGFX gfx
git clone -q --depth 1 -b 2.6.1 https://github.com/h2zero/NimBLE-Arduino nimble
