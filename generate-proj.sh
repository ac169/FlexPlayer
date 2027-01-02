#! /usr/bin/env bash
#
# Copyright (C) 2024 Matt Reach<qianlongxu@gmail.com>

# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

THIS_DIR=$(DIRNAME=$(dirname "$0"); cd "$DIRNAME"; pwd)
cd "$THIS_DIR"

set -e

export MY_PROJECT_DIR="$THIS_DIR"
USE_XCODE27=false
spec="FlexPlayer.yml"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --xcode27)
            USE_XCODE27=true
            shift
            ;;
        *)
            echo "Error: Unknown argument '$1'." >&2
            exit 1
            ;;
    esac
done

if [[ "$USE_XCODE27" == true ]]; then
    if xcode_version=$(xcodebuild -version 2>/dev/null) &&
       [[ $xcode_version =~ ^Xcode[[:space:]]+([0-9]+) ]] &&
       (( BASH_REMATCH[1] >= 27 )); then
        echo "Notice: --xcode27 flag detected with Xcode ${BASH_REMATCH[1]}. Using FlexPlayer-Xcode27.yml (minimum OS deployment targets are raised)."
        spec="FlexPlayer-Xcode27.yml"
    else
        echo "Error: The --xcode27 option requires Xcode 27 or later. Current version: ${xcode_version:-unknown}." >&2
        echo "Aborted. Run without --xcode27 to use the default backward-compatible configuration (FlexPlayer.yml)." >&2
        exit 1
    fi
else
    echo "Notice: Using default configuration (FlexPlayer.yml) to maintain maximum backward compatibility with older OS versions."
    echo "Hint: If you are building in an Xcode 27+ environment and require updated deployment targets, re-run with '--xcode27'."
fi

if [[ ! -f "$spec" ]]; then
    echo "Error: Configuration file '$spec' not found." >&2
    exit 1
fi

xcodegen -p . -s "$spec"

cat <<EOF

Xcode project generated successfully using $spec.

IMPORTANT: Before building, ensure precompiled dependencies (FFmpeg and libass)
are installed for ALL platforms inside the 'flexffmpeg' directory with an
explicit FFmpeg version (default: ffmpeg6):

  cd flexffmpeg
  ./main.sh install -p android -l "ass ffmpeg6"
  ./main.sh install -p ios -l "ass ffmpeg6"
  ./main.sh install -p macos -l "ass ffmpeg6"
  ./main.sh install -p tvos -l "ass ffmpeg6"
  cd ..

Note: All platforms must be installed, otherwise the build will fail.

EOF

