# Generated regression fixtures

These are project-generated dry inputs not hardware captures, commercial music or manufacturer assets. The generator is source/tools/make_test_audio.py; hashes and roles are in FIXTURES.json. The C++ portable suite also creates its own numerical fixtures in the selected build output directory. The optional Mac SDK host can render decoded interleaved stereo float32 to compare two builds exactly. Mono files are duplicated to stereo for that host; no resampling is required.
