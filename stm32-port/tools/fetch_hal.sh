#!/usr/bin/env bash
# Fetch the STM32CubeG0 HAL, CMSIS device and CMSIS core sources into
# stm32-port/Drivers/ using the same folder layout STM32CubeIDE generates.
# Versions are pinned so every build uses the same ST sources.
set -euo pipefail

HAL_TAG="v1.4.7"            # STMicroelectronics/stm32g0xx_hal_driver
DEVICE_TAG="v1.4.5"         # STMicroelectronics/cmsis_device_g0
CORE_TAG="v5.9.0_20250520"  # STMicroelectronics/cmsis_core

PORT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
DRIVERS="$PORT_DIR/Drivers"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

clone() {
  git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$2" \
    "https://github.com/STMicroelectronics/$1.git" "$TMP/$1"
}

clone stm32g0xx_hal_driver "$HAL_TAG"
clone cmsis_device_g0 "$DEVICE_TAG"
clone cmsis_core "$CORE_TAG"

rm -rf "$DRIVERS"
mkdir -p "$DRIVERS/STM32G0xx_HAL_Driver" \
         "$DRIVERS/CMSIS/Device/ST/STM32G0xx" \
         "$DRIVERS/CMSIS/Include"

cp -r "$TMP/stm32g0xx_hal_driver/Inc" "$TMP/stm32g0xx_hal_driver/Src" \
      "$DRIVERS/STM32G0xx_HAL_Driver/"
cp -r "$TMP/cmsis_device_g0/Include" "$TMP/cmsis_device_g0/Source" \
      "$DRIVERS/CMSIS/Device/ST/STM32G0xx/"
cp "$TMP/cmsis_core/Include/"*.h "$DRIVERS/CMSIS/Include/"

cat > "$DRIVERS/VERSIONS.txt" <<EOF
stm32g0xx_hal_driver $HAL_TAG
cmsis_device_g0      $DEVICE_TAG
cmsis_core           $CORE_TAG
EOF

echo "STM32CubeG0 sources installed in $DRIVERS"
