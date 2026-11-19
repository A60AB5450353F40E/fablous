cd build || { echo "ERROR: no build directory"; exit 1; }
make     || { echo "ERROR: build failed";           exit 1; }
cd ..    || exit 1

(
  ./build/abla_ticks_test && ./build/abla_ticks_test --generate --out ../tests/abla/abla_ticks.json &&
  ./build/asert_ticks_test && ./build/asert_ticks_test --generate --out ../tests/asert/asert.json &&
  ./build/bip34_test && ./build/bip34_test --generate --out ../tests/bip34/bip34.json &&
  ./build/parking_finalization_ticks_test && ./build/parking_finalization_ticks_test --generate --out ../tests/parking_finalization/parking_finalization.json &&
  ./build/ticks_test && ./build/ticks_test --generate --out ../tests/ticks/ticks.json &&
  ./build/timelock_ticks_test && ./build/timelock_ticks_test --generate --out ../tests/timelock/timelock.json &&
  ./build/subsidy_ticks_test && ./build/subsidy_ticks_test --generate --out ../tests/subsidy/subsidy.json &&
  ./build/ftl_test && ./build/ftl_test --generate --out ../tests/ftl/ftl.json
) || { echo "ERROR: not all vectors generated"; exit 1; }

echo "all vectors generated"
