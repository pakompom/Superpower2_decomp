# SuperPower 2 decompilation

This project reconstructs the C++ source for **SuperPower 2, Steam 1.5.7**
(Windows x86). The client and server come from the official modding SDK.
The engine, renderer, sound, database adapter, launcher, video utility and
shared libraries were reverse-engineered from the game binaries and SDK interfaces.

[Build and run](docs/build.md) · [Source guide](docs/components.md) · [Compare functions](docs/comparison.md)

## Coverage

<!-- build.py compare: coverage -->

| Module | Exact functions | Exact bytes | Fuzzy functions | Fuzzy bytes |
| --- | ---: | ---: | ---: | ---: |
| `client` | 3,440 / 3,464 (99.31%) | 96.76% | 99.51% | 98.14% |
| `server` | 2,141 / 2,163 (98.98%) | 91.91% | 99.45% | 95.56% |
| `ginger_sdk` | 1,663 / 1,730 (96.13%) | 82.72% | 96.36% | 84.05% |
| `ginger_graphic_dx` | 1,236 / 1,286 (96.11%) | 76.22% | 96.27% | 78.68% |
| `ginger_sound_dx` | 71 / 71 (100.00%) | 100.00% | 100.00% | 100.00% |
| `firebird_adapter` | 90 / 90 (100.00%) | 100.00% | 100.00% | 100.00% |
| `joshua` | 58 / 64 (90.62%) | 55.15% | 90.62% | 55.15% |
| `video_config` | 58 / 58 (100.00%) | 100.00% | 100.00% | 100.00% |
| **Total** | 8,757 / 8,926 (98.11%) | 91.66% | 98.36% | 93.69% |

<!-- end coverage -->

**Exact** means the machine code matches after resolving addresses.
**Fuzzy** also accepts differences such as register allocation.
[Coverage](docs/comparison.md#reading-the-numbers) counts whole functions
in identified game code.

## Build

Set up [Wine and the x86 toolchain](docs/build.md#requirements), then run

```sh
python3 build.py doctor
python3 build.py build
```

All eight modules build without the original game or its SDK libraries.
Game assets are not included. You need your own Steam copy of SuperPower 2
to [play](docs/build.md#run-on-windows)
or [compare the binaries](docs/comparison.md#setup).

[Source credits and licenses](docs/components.md#third-party-code-and-notices)
