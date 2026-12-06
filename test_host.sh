#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for src in test_*.cpp; do
  "${CXX:-g++}" -std=c++17 -frounding-math -fno-fast-math -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all "$src" -o "$tmp/test"
  "$tmp/test"
  echo "PASS $src"
done
javac -d "$tmp" app/src/main/java/org/twinswitch/CompatibilityPlanner.java test_compatibility.java
java -cp "$tmp" test_compatibility
javac -d "$tmp" app/src/main/java/org/twinswitch/GameFilePolicy.java test_gamefiles.java
java -cp "$tmp" org.twinswitch.test_gamefiles
javac -d "$tmp" app/src/main/java/org/twinswitch/LibraryIndex.java test_library_index.java
java -cp "$tmp" org.twinswitch.test_library_index
javac -d "$tmp" app/src/main/java/org/twinswitch/NroArtwork.java test_nro_artwork.java
java -cp "$tmp" org.twinswitch.test_nro_artwork
javac -d "$tmp" app/src/main/java/org/twinswitch/PcmInputBuffer.java test_pcm.java
java -cp "$tmp" org.twinswitch.test_pcm
# Host JNI bridge test, independent of Android AudioRecord/Vulkan.
jdk=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")
"${CXX:-g++}" -std=c++17 -frounding-math -fno-fast-math -Wall -Wextra -Werror -shared -fPIC -I"$jdk/include" -I"$jdk/include/linux" app/src/main/cpp/mic_jni.cpp -o "$tmp/libmic_test.so"
javac -d "$tmp/jni" host_tests/org/twinswitch/MicDiagnostic.java
java -cp "$tmp/jni" org.twinswitch.MicDiagnostic "$tmp/libmic_test.so"
"${CXX:-g++}" -std=c++17 -frounding-math -fno-fast-math -Wall -Wextra -Werror -shared -fPIC -I"$jdk/include" -I"$jdk/include/linux" app/src/main/cpp/audio_out_jni.cpp -o "$tmp/libaudio_out_test.so"
javac -d "$tmp/jni" host_tests/org/twinswitch/AudioOutputDiagnostic.java
java -cp "$tmp/jni" org.twinswitch.AudioOutputDiagnostic "$tmp/libaudio_out_test.so"
javac -d "$tmp" app/src/main/java/org/twinswitch/LocalRoom.java test_room.java
java -cp "$tmp" org.twinswitch.test_room
"${CXX:-g++}" -std=c++17 -frounding-math -fno-fast-math -Wall -Wextra -Werror -shared -fPIC -I"$jdk/include" -I"$jdk/include/linux" app/src/main/cpp/network_jni.cpp -o "$tmp/libnetwork_test.so"
javac -cp "$tmp" -d "$tmp" app/src/main/java/org/twinswitch/FrameSync.java app/src/main/java/org/twinswitch/GuestRoomDiagnostic.java test_guest_room.java test_frame_sync.java
java -cp "$tmp" org.twinswitch.test_guest_room "$tmp/libnetwork_test.so"
java -cp "$tmp" org.twinswitch.test_frame_sync
"${CXX:-g++}" -std=c++17 -frounding-math -fno-fast-math -Wall -Wextra -Werror -shared -fPIC -I"$jdk/include" -I"$jdk/include/linux" app/src/main/cpp/file_boot_jni.cpp -o "$tmp/libfile_boot_test.so"
javac -d "$tmp/jni" app/src/main/java/org/twinswitch/ExecutableDiagnostic.java test_executable_diagnostic.java
java -cp "$tmp/jni" org.twinswitch.test_executable_diagnostic "$tmp/libfile_boot_test.so"
javac -d "$tmp" app/src/main/java/org/twinswitch/ExecutableDiagnostic.java app/src/main/java/org/twinswitch/PackageInspector.java test_package.java
java -cp "$tmp" org.twinswitch.test_package
javac -d "$tmp/jni" app/src/main/java/org/twinswitch/ExecutableDiagnostic.java app/src/main/java/org/twinswitch/PackageInspector.java test_package_boot.java
java -cp "$tmp/jni" org.twinswitch.test_package_boot "$tmp/libfile_boot_test.so"

javac -d "$tmp/jni" app/src/main/java/org/twinswitch/ExecutableDiagnostic.java app/src/main/java/org/twinswitch/PackageInspector.java app/src/main/java/org/twinswitch/BundledDiagnostics.java test_bundled_diagnostics.java
java -cp "$tmp/jni" org.twinswitch.test_bundled_diagnostics "$tmp/libfile_boot_test.so"

javac -d "$tmp" app/src/main/java/org/twinswitch/GameFilePolicy.java app/src/main/java/org/twinswitch/LocalGameStore.java test_local_game_store.java
java -cp "$tmp" org.twinswitch.test_local_game_store

javac -d "$tmp/jni" app/src/main/java/org/twinswitch/GameFilePolicy.java app/src/main/java/org/twinswitch/LocalGameStore.java app/src/main/java/org/twinswitch/ExecutableDiagnostic.java test_guest_save_persistence.java
java -cp "$tmp/jni" org.twinswitch.test_guest_save_persistence "$tmp/libfile_boot_test.so"

javac -cp "$tmp/jni" -d "$tmp/jni" test_save_recovery.java
java -cp "$tmp/jni" org.twinswitch.test_save_recovery "$tmp/libfile_boot_test.so"

javac -d "$tmp" app/src/main/java/org/twinswitch/MemoryBudget.java test_memory_budget.java
java -cp "$tmp" org.twinswitch.test_memory_budget

javac -d "$tmp" app/src/main/java/org/twinswitch/ControllerInput.java test_controller.java
java -cp "$tmp" org.twinswitch.test_controller

javac -cp "$tmp/jni" -d "$tmp/jni" app/src/main/java/org/twinswitch/PlayerProfiles.java test_player_profiles.java
java -cp "$tmp/jni" org.twinswitch.test_player_profiles "$tmp/libfile_boot_test.so"
