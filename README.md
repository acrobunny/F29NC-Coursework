# FTP Library

A reusable C++17 FTP client/server library for embedded systems.

## Requirements

Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build libboost-dev git
```

Catch2 is downloaded automatically if it is not installed.

## Building

Builds use CMake presets, each building into `build/<preset>`:

```bash
cmake --preset <preset>
cmake --build --preset <preset>
```

| Preset    | Use                                                         |
|-----------|-------------------------------------------------------------|
| `debug`   | Development build with unit tests                           |
| `release` | Optimised build                                             |
| `asan`    | Unit tests under AddressSanitizer + UBSan                   |
| `tsan`    | Unit tests under ThreadSanitizer                            |
| `server`  | Library and server app only (e.g. for a Raspberry Pi)       |
| `client`  | Demo app, integration and performance tests                 |
| `docs`    | Doxygen documentation                                       |

## Testing

```bash
cmake --build --preset tests     # build and run all unit tests (debug)
ctest --preset unit              # unit tests through CTest
ctest --preset asan              # under AddressSanitizer + UBSan
ctest --preset tsan              # under ThreadSanitizer
ctest --preset integration       # against a running server app
```

If ThreadSanitizer fails with `unexpected memory mapping`, run it with
`setarch $(uname -m) -R ctest --preset tsan`.

The integration tests expect a server at `FTP_TEST_HOST` (set in the `client`
preset). To test on one machine, start the server as in the demo below and
configure with `cmake --preset client -DFTP_TEST_HOST=127.0.0.1`.

## Running the demo

The demo uploads a file, downloads it again and checks the two match.
It runs on one machine using two terminals, after building the `client` preset.

Terminal 1, the server:

```bash
mkdir -p /tmp/ftp-root
./build/client/apps/FTP_Server --root /tmp/ftp-root --address 127.0.0.1 --raw-port 2122
```

Terminal 2, the client:

```bash
head -c 50M /dev/urandom > /tmp/demo.bin
./build/client/apps/FTP_Demo --host 127.0.0.1 --file /tmp/demo.bin
```

To use a second machine (e.g. a Raspberry Pi), build the `server` preset
there, run `./build/server/apps/FTP_Server --root <folder>`, and pass its
address to `--host`.

## Layout

| Folder   | Contents                                                |
|----------|---------------------------------------------------------|
| `core`   | Shared protocol code (control channel, data, checksums) |
| `server` | Server role                                             |
| `client` | Client role                                             |
| `apps`   | Server app and demo                                     |
| `tests`  | Unit, integration and performance tests                 |
| `docs`   | Doxygen design documentation                            |