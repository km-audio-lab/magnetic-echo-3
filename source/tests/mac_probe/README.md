# Optional native Mac SDK verification host

GPL-3.0-or-later scaffold adapted from the Linux SDK test host: Mac CFBundle entry/exit and Cocoa initialization; no X11 UI or Linux malloc instrumentation. This host is not a DAW UI test and makes no fresh Mac zero-allocation claim.

Configure this directory with KMA_SOURCE pointing to the public source directory, KMA_JUCE to the verified extracted JUCE source, and KMA_DSP_LIBRARY to the built libmagnetic_dsp.a. Build with native AppleClang/CMake and run the executable with the VST3 executable path and a fresh output directory. Set KMA_PRESET_DIRECTORY to the included source/VST3_presets directory to verify actual packaged preset loading. KMA_EXPECTED_PRODUCT optionally sets another expected product name, for comparing with a different build; the default is Magnetic Echo 3.

The host tests all fourteen programs, state recall, automation/MIDI and basic rates/blocks/layouts. --render accepts a program index, rate, interleaved stereo float32 input and output, with optional --sweep. Included WAV fixtures can be decoded without resampling. The source generator and tests are included; optional Python listening generators require NumPy/SciPy. All nine machine/mode scenes and intended factory settings are defined in MagneticParams.hpp.
