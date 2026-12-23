# Goggles N3 compatibility check

Static check of `libapp_util.so` downloaded from a Goggles N3. The Sounds manifest
targets firmware `01.00.0900`. The library alone does not establish the running
firmware version.

- Android NDK `llvm-readelf` identified a 64-bit AArch64 shared object. All four
  symbols used by Sounds are defined in the dynamic symbol table: `buzzer_play`,
  `gs_buzzer_playback`, `BuzzerManager::getInstance()`, and
  `BuzzerManager::playBack(int, int, int)`.
- The library has an `R_AARCH64_JUMP_SLOT` relocation for `gs_buzzer_playback`.
  `llvm-objdump` confirmed that `SoundWithBuzzerPolicy::playBack` calls that
  function through the PLT. This is the call path the volume hook expects.

These checks support the current port's symbol names and call path. The dynamic
symbol table does not establish the C function signatures or which library wins
symbol resolution when the goggles run. A bench test still needs to confirm that
the hooks run, that custom clicks work, and that warning tones stay audible with
**Apply to all sounds** off. No mod was installed for this check.
