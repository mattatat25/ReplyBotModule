#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT
mkdir -p "$test_dir/mesh/generated/meshtastic"
for header in configuration.h Arduino.h Channels.h MeshService.h NodeDB.h SinglePortModule.h main.h mesh/MeshTypes.h mesh/generated/meshtastic/mesh.pb.h; do
    printf '#include "TestEnvironment.h"\n' > "$test_dir/$header"
done
flags=(-std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -g)
g++ "${flags[@]}" tests/replybot_logic_test.cpp -o "$test_dir/logic"
"$test_dir/logic"
for excluded in 0 1; do
    g++ "${flags[@]}" -DMESHTASTIC_EXCLUDE_PKI="$excluded" -I"$test_dir" -Itests/stubs \
        ReplyBotModule.cpp tests/replybot_module_test.cpp -o "$test_dir/module-$excluded"
    "$test_dir/module-$excluded"
done
