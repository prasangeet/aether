<!-- Aether: an experimental 3D game engine built with C++20 and Vulkan. -->
<h1 align="center">Aether</h1>

<p align="center"><strong>An experimental 3D game engine built from the ground up with modern C++ and Vulkan.</strong></p>
<p align="center"><img src="assets/mascot.png" alt="Aether mascot" width="220"></p>

## Documentation

The documentation is a single-page app: the navigation stays fixed on the left while selected pages load in the content panel.

- [Documentation portal](docs/index.html)
- [Technical reference](docs/reference.html)
- [Full Vulkan tutorial](docs/tutorial/index.html)

### Preview locally

Do not open the HTML file directly with `file://`; browsers block fetch requests used by dynamic navigation. Start a local server from the repository root:

```bash
python3 -m http.server 8000 --directory docs
```

Then open [http://localhost:8000](http://localhost:8000).

### Publish with GitHub Pages

In this repository, open **Settings → Pages**. Under **Build and deployment**, select **Deploy from a branch**, then choose **main** and **/docs**, and save. After GitHub finishes its first deployment, the website will be available at:

**https://prasangeet.github.io/aether/**

The GitHub `blob/main` links show HTML source; use the Pages URL to view the rendered documentation app.

## About

Aether is an experimental 3D game engine written in modern C++. Vulkan provides low-level graphics access, SDL3 handles the platform and window layer, and GLM provides mathematics. The immediate goal is to establish a maintainable rendering foundation before adding higher-level engine systems.

## Current features

- Vulkan instance, physical-device, logical-device, and queue setup.
- Swapchain creation, image views, presentation, and resize recreation.
- Dynamic rendering and graphics pipeline creation.
- Vertex and index buffers, with indexed geometry drawing.
- Uniform buffers and descriptor binding.
- Depth attachment and depth testing.
- SDL3 window lifecycle and input.
- Free-fly camera navigation and frame timing.

## Technology stack

| Technology | Role |
| --- | --- |
| C++20 | Engine implementation |
| Vulkan | Low-level graphics API |
| SDL3 | Window creation and input |
| GLM | Mathematics and transformation matrices |
| CMake | Build configuration |
| Ninja | Build backend |

## Getting started

### Requirements

- A C++20-compatible compiler (GCC or Clang).
- CMake 3.25 or newer.
- Ninja (recommended).
- Vulkan development headers, loader, and a working driver.
- SDL3 and GLM development packages.
- Vulkan validation layers when validation is enabled.

### Clone and build

```bash
git clone https://github.com/prasangeet/aether.git
cd aether
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

### Run the sandbox

Run it from the repository root because shader paths are relative to `assets/shaders/`.

```bash
./build/sandbox/AetherSandbox
```

## Controls

| Input | Action |
| --- | --- |
| W / S | Move forward / backward |
| A / D | Strafe left / right |
| E / Q | Move up / down |
| Hold right mouse button and move | Look around |

## Repository layout

```text
aether/
├── assets/                 # Logo, mascot, GLSL and SPIR-V shaders
├── docs/                   # Documentation app, technical reference and tutorial
├── engine/
│   ├── include/Aether/     # Public engine headers
│   ├── src/                # Engine implementation
│   └── CMakeLists.txt
├── sandbox/
│   ├── src/main.cpp
│   └── CMakeLists.txt
├── CMakeLists.txt
└── README.md
```

## Development direction

Future work includes scene/entity/component management, model loading, textures and materials, lighting, shadowing, a scene editor, physics, animation, and scripting. These are goals, not claims about current functionality.
