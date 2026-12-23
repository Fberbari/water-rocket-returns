#!/usr/bin/env bash
# One-time host setup for the water-rocket flight computer (Xubuntu / Ubuntu).
# Installs the apt-side tools and checks the ST tools you install by hand.
set -euo pipefail

echo "==> Installing apt packages (needs sudo)"
sudo apt-get update
sudo apt-get install -y git make python3 python3-serial tio

echo "==> Adding $USER to the 'dialout' group (serial port access)"
if id -nG "$USER" | grep -qw dialout; then
  echo "    already a member"
else
  sudo usermod -aG dialout "$USER"
  echo "    added - LOG OUT AND BACK IN for this to take effect"
fi

echo "==> Checking ST tools (install these from st.com first, see README.md)"
ok=1
for t in STM32_Programmer_CLI arm-none-eabi-gcc cmake ninja; do
  if command -v "$t" >/dev/null 2>&1; then
    printf '    %-22s %s\n' "$t" "$(command -v "$t")"
  else
    printf '    %-22s MISSING\n' "$t"; ok=0
  fi
done
if [ "$ok" = 0 ]; then
  cat <<'MSG'

Some tools are not on PATH. After installing STM32CubeCLT, add its folders to
~/.bashrc, e.g. (adjust the version/path to what the installer used):

  export CUBECLT=/opt/st/stm32cubeclt_1.23.0
  export PATH="$CUBECLT/GNU-tools-for-STM32/bin:$CUBECLT/STM32CubeProgrammer/bin:$CUBECLT/CMake/bin:$CUBECLT/Ninja/bin:$PATH"

Then open a new terminal and run this script again.
MSG
  exit 1
fi

echo "==> Looking for the Nucleo (plug it in via USB)"
STM32_Programmer_CLI -l st-link || true
ls /dev/ttyACM* 2>/dev/null || echo "    no /dev/ttyACM* yet - is the board plugged in?"
echo "==> Done."
