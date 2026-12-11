<!-- Aether: an experimental 3D game engine built with C++20 and Vulkan. -->
<h1 align="center">Aether</h1>

<p align="center">
  <strong>An experimental 3D game engine built from the ground up with modern C++ and Vulkan.</strong>
</p>

<p align="center">
  <img src="assets/mascot.png" alt="Aether mascot" width="190">
</p>

<p align="center">
  <a href="https://github.com/prasangeet/aether/stargazers"><img src="https://img.shields.io/github/stars/prasangeet/aether?style=flat-square&color=ed343d" alt="GitHub stars"></a>
  <a href="https://github.com/prasangeet/aether/network/members"><img src="https://img.shields.io/github/forks/prasangeet/aether?style=flat-square&color=ed343d" alt="GitHub forks"></a>
  <a href="https://github.com/prasangeet/aether/issues"><img src="https://img.shields.io/github/issues/prasangeet/aether?style=flat-square&color=ed343d" alt="Open issues"></a>
  <a href="https://github.com/prasangeet/aether/commits/main"><img src="https://img.shields.io/github/last-commit/prasangeet/aether?style=flat-square&color=ed343d" alt="Last commit"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-ed343d?style=flat-square" alt="MIT License"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++20">
  <img src="https://img.shields.io/badge/Graphics-Vulkan-AC162C?style=flat-square&logo=vulkan&logoColor=white" alt="Vulkan">
  <img src="https://img.shields.io/badge/Platform-SDL3-6B4FBB?style=flat-square" alt="SDL3">
  <img src="https://img.shields.io/badge/Build-CMake-064F8C?style=flat-square&logo=cmake&logoColor=white" alt="CMake">
  <img src="https://img.shields.io/badge/Backend-Ninja-2D7A46?style=flat-square" alt="Ninja">
  <img src="https://img.shields.io/badge/Status-Early%20Development-D97706?style=flat-square" alt="Early development">
</p>

---

## Overview

**Aether** is an experimental 3D game engine written in modern C++. Vulkan provides low-level graphics access, SDL3 handles the platform and window layer, and GLM provides mathematics.

The project is being developed from first principles. The current priority is a maintainable rendering foundation and clear subsystem boundaries before adding higher-level engine systems.

## Documentation

The project documentation is a single-page app: the navigation remains on the left while selected pages load in the content panel.

| Resource | Description |
| --- | --- |
| [Documentation portal](docs/index.html) | Entry point for all Aether documentation |
| [Technical reference](docs/reference.html) | Current architecture, implementation status, APIs, and source references |
| [Full Vulkan tutorial](docs/tutorial/index.html) | Step-by-step learning guide, with chapters and implementation explanations |

### Preview the documentation locally

The documentation uses client-side navigation and page loading. Do not open `docs/index.html` directly using `file://`; browsers block the fetch requests required by the app. Start a local HTTP server from the repository root:

```bash
python3 -m http.server 8000 --directory docs
```

Then open [http://localhost:8000](http://localhost:8000).

### Publish with GitHub Pages

To publish the documentation website, open **Settings → Pages** in this repository. Under **Build and deployment**, select **Deploy from a branch**, then choose **main** and **/docs**, and save.

Once GitHub Pages has completed deployment, the site will be available at:

**https://prasangeet.github.io/aether/**

The GitHub `blob/main` links display source files; use the Pages URL to view the rendered documentation app.

## Current features

- **Vulkan initialization:** instance creation, physical-device selection, queue-family discovery, logical-device and surface setup.
- **Swapchain management:** swapchain creation, image views, presentation, and recreation after framebuffer resizing.
- **Dynamic rendering:** rendering through Vulkan's dynamic-rendering commands.
- **Graphics pipeline:** shader modules, pipeline layout, vertex input, and graphics pipeline setup.
- **GPU buffers:** a reusable Vulkan buffer abstraction with CPU-visible memory uploads.
- **Indexed geometry:** vertex and index buffers used to draw indexed geometry.
- **Uniform buffers:** model, view, and projection matrices supplied to shaders through descriptor binding.
- **Depth testing:** depth attachment creation, layout transitions, and depth-based fragment testing.
- **Platform and input:** SDL3 window lifecycle, event polling, keyboard state, and mouse input.
- **Camera navigation:** frame-rate-independent free-fly movement and right-mouse-button look.
- **Frame timing:** a small time utility that measures frame delta time.

## Technology stack

| Technology | Role |
| --- | --- |
| C++20 | Engine implementation |
| Vulkan | Low-level graphics API |
| SDL3 | Window creation, events, and input |
| GLM | Mathematics and transformation matrices |
| CMake | Build configuration |
| Ninja | Recommended build backend |

## Getting started

### Requirements

- A C++20-compatible compiler, such as GCC or Clang.
- CMake 3.25 or newer.
- Ninja (recommended).
- Vulkan development headers and loader, plus a working Vulkan driver.
- SDL3 development package with its CMake package configuration.
- GLM development package with its CMake package configuration.
- Vulkan validation layers if validation is enabled.

Package names and installation commands vary by operating system and distribution. Make sure CMake can locate Vulkan, SDL3, and GLM before configuring the project.

### Clone

```bash
git clone https://github.com/prasangeet/aether.git
cd aether
```

### Configure and build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

To disable the sandbox executable:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DAETHER_BUILD_SANDBOX=OFF
```

Vulkan validation is enabled by default. To disable it:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DAETHER_ENABLE_VALIDATION=OFF
```

### Run the sandbox

Run the executable from the repository root because shader paths are relative to `assets/shaders/`.

```bash
./build/sandbox/AetherSandbox
```

## Controls

| Input | Action |
| --- | --- |
| Hold **W** | Move forward |
| Hold **S** | Move backward |
| Hold **A** | Strafe left |
| Hold **D** | Strafe right |
| Hold **E** | Move up |
| Hold **Q** | Move down |
| Hold **Right Mouse Button** and move the mouse | Look around |

Camera movement is scaled by frame delta time, so movement speed is not directly tied to the frame rate.

## Repository layout

```text
aether/
├── assets/
│   ├── logo.png
│   ├── mascot.png
│   └── shaders/               # GLSL source and compiled SPIR-V
├── docs/
│   ├── assets/                # Shared documentation styles and scripts
│   ├── tutorial/              # Chapter-based Vulkan tutorial
│   ├── 404.html               # Legacy documentation URL redirects
│   └── index.html             # Single-page documentation app
├── engine/
│   ├── include/Aether/        # Public engine headers
│   ├── src/                   # Engine implementation
│   └── CMakeLists.txt
├── sandbox/
│   ├── src/main.cpp           # Sandbox entry point
│   └── CMakeLists.txt
├── CMakeLists.txt
├── LICENSE
└── README.md
```

The engine is built as a static library named `AetherEngine`. The sandbox is a separate executable that links against it.

## Development direction

Future work includes:

- Scene/entity/component management and transform hierarchies.
- Mesh and model loading.
- Texture and material systems.
- Lighting and shadowing.
- An editor and visual scene workflow.
- Physics, animation, audio, and scripting.

These are development goals, not claims about current functionality. The immediate priority is a reliable rendering foundation and a maintainable architecture.

## Contributing

Focused bug reports, discussions, and contributions are welcome.

Before opening a pull request:

1. Keep changes focused and consistent with the existing C++ style.
2. Configure and build the project with CMake.
3. Test changes in the sandbox where applicable.
4. Include relevant implementation and testing details in the pull request description.

For substantial architectural changes, opening an issue or discussion first is recommended.

## License

Aether is licensed under the **MIT License**. See the [LICENSE](LICENSE) file for the full license text.

---

<p align="center"><sub>Built with C++, Vulkan, and curiosity.</sub></p>
