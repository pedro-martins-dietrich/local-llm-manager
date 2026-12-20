# Local LLM Manager

A lightweight, cross-platform desktop application for configuring, launching and monitoring local LLM servers powered by [llama.cpp](https://github.com/ggml-org/llama.cpp).


## Features

- Easy to understand UI to launch llama-server.
- Configurable llama-server parameters with contextual tooltips.
- Automatic GGUF model discovery and metadata extraction.
- Named configuration profiles and per-model settings.
- Server lifecycle management and live console output.
- CPU, RAM, GPU and VRAM monitoring.
- Estimated model memory requirements.
- Prompt processing and token generation statistics.
- Persistent application preferences.
- Generated server command preview and clipboard support.
- Status check on MCP servers.


## Requirements

- C++23 compatible compiler;
- CMake 3.24 or newer;
- [vcpkg](https://github.com/microsoft/vcpkg);
- OpenGL-compatible graphics device;
- [llama.cpp](https://github.com/ggml-org/llama.cpp/releases) server executable and GGUF model files;

Third-party dependencies are automatically installed through vcpkg in manifest mode:

- Dear ImGui
- GLFW
- Native File Dialog Extended
- libcurl


## UI Overview

![Printscreen of the user interface](/resources/images/program_printscreen.png)

- Top: Status of the llama-server and MCP servers;
- Left column, top panel: LLM models selection;
- Left column, bottom panel: Hardware monitoring;
- Main panel: llama-server control, profile management, configurations;
- Bottom: llama-server logs.


## Usage

1. Launch Local LLM Manager.
2. Configure the path to the llama-server executable.
3. Select the directory containing your GGUF models.
4. Select a model and configure its parameters.
5. Start the server.
6. Connect an OpenAI-compatible client to `http://127.0.0.1:8080`, or the configured address.


## Building

Ensure `VCPKG_ROOT` points to your vcpkg installation.
It is recommended to create the environment variable `VCPKG_TOOLCHAIN` with the value `$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VCPKG_TOOLCHAIN"
cmake --build build --config Release --parallel
```


## Testing

```sh
ctest --test-dir build -C Release --output-on-failure
```


## Installation

Install directly using CMake:

```sh
cmake --install build --config Release
```

Alternatively, generate a distribution package using CPack:

```sh
cpack --config build/CPackConfig.cmake -C Release -G ZIP
```

On Windows, an installer can also be generated using the NSIS generator, provided NSIS is installed.


## Project Structure

```text
src/
├── config/      # Preferences and configuration profiles
├── model/       # GGUF discovery and metadata
├── platform/    # Platform-specific functionality
├── server/      # Server command generation
├── services/    # External service monitoring
└── ui/          # Graphical user interface
tests/           # Automated tests
resources/       # Application resources
```


## Notes

- The llama-server application, model weights and external tool servers are not bundled with the application.
- Inference is performed entirely by llama.cpp.
- Hardware monitoring capabilities vary across operating systems.
- The code was created with AI assistance.
