#!/usr/bin/env bash
# Generate Content/Materials/*.uasset headlessly. Build RANK8Editor first.
# After running: git diff Config/ must show only intended changes (Hand_off rule).
set -euo pipefail
ENGINE="$HOME/UnrealEngine/Linux_Unreal_Engine_5.8.4"
PROJECT="$HOME/RANK8/RANK8.uproject"
SCRIPT="$(cd "$(dirname "$0")" && pwd)/gen_r8_materials.py"
env XDG_CONFIG_HOME=/tmp/ue-config XDG_CACHE_HOME=/tmp/ue-cache XDG_DATA_HOME=/tmp/ue-data \
  "$ENGINE/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PROJECT" \
  -run=pythonscript -Script="$SCRIPT" \
  -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput \
  -DisablePlugins=AndroidFileServer "$@"