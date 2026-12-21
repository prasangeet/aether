
add_executable(AetherSceneHierarchyTests
    SceneHierarchyTests.cpp
)

target_link_libraries(AetherSceneHierarchyTests
    PRIVATE
        AetherEngine
)

target_compile_features(AetherSceneHierarchyTests
    PRIVATE
        cxx_std_20
)

add_test(
    NAME AetherSceneHierarchyTests
    COMMAND AetherSceneHierarchyTests
)
