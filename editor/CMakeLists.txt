
# ============================================================
# Dear ImGui
# ============================================================

add_library(AetherImGui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp

    # std::string support for ImGui::InputText.
    third_party/imgui/misc/cpp/imgui_stdlib.cpp

    # SDL3 platform backend.
    third_party/imgui/backends/imgui_impl_sdl3.cpp

    # Vulkan rendering backend.
    third_party/imgui/backends/imgui_impl_vulkan.cpp
)

target_include_directories(AetherImGui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/backends
)

target_link_libraries(AetherImGui
    PUBLIC
        SDL3::SDL3
        Vulkan::Vulkan
)

target_compile_features(AetherImGui PUBLIC cxx_std_20)


# ============================================================
# Aether Editor
# ============================================================

add_executable(AetherEditor
    src/main.cpp
    src/Core/EditorApplication.cpp

    src/UI/EditorUI.cpp
    src/UI/EditorPanelManager.cpp

    src/UI/Panels/HierarchyPanel.cpp
    src/UI/Panels/ScenePanel.cpp
    src/UI/Panels/InspectorPanel.cpp
    src/UI/Panels/ConsolePanel.cpp

    src/Renderer/EditorRenderer.cpp

    src/UI/Inspectors/ComponentInspectorRegistry.cpp
    src/UI/Inspectors/Components/TransformComponentInspector.cpp
    src/UI/Inspectors/Components/NameComponentInspector.cpp
    src/UI/Inspectors/Components/MeshComponentInspector.cpp
)

target_include_directories(AetherEditor
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/IconFontCppHeaders
)

target_compile_definitions(AetherEditor
    PRIVATE
        AETHER_EDITOR_FONT_DIR="${PROJECT_SOURCE_DIR}/assets/fonts"
)

target_link_libraries(AetherEditor
    PRIVATE
        AetherEngine
        AetherImGui
        AetherImGuizmo
)

target_compile_features(AetherEditor PRIVATE cxx_std_20)

# ============================================================
# ImGuizmo
# ============================================================

add_library(AetherImGuizmo STATIC
    third_party/ImGuizmo/src/ImGuizmo.cpp
)

target_include_directories(AetherImGuizmo
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/ImGuizmo/src
)

target_link_libraries(AetherImGuizmo
    PUBLIC
        AetherImGui
)

target_compile_features(AetherImGuizmo PUBLIC cxx_std_20)
