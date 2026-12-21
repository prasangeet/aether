
#include <Aether/Scene/Scene.hpp>

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int failures = 0;
int testsRun = 0;

void Check(bool condition, const std::string &description) {
  ++testsRun;

  if (!condition) {
    ++failures;
    std::cerr << "[FAIL] " << description << '\n';
  } else {
    std::cout << "[PASS] " << description << '\n';
  }
}

void TestEntityCreation() {
  Aether::Scene scene;

  const auto parent = scene.CreateEntity("Parent");
  const auto child = scene.CreateEntity("Child");

  Check(parent.IsValid(), "Create parent entity");
  Check(child.IsValid(), "Create child entity");
  Check(scene.GetEntityCount() == 2, "Entity count after creation");
  Check(scene.GetChildren(parent).empty(), "New entity has no children");
  Check(!scene.GetParent(parent).IsValid(), "New entity has no parent");
}

void TestParentChildRelationship() {
  Aether::Scene scene;

  const auto parent = scene.CreateEntity("Parent");
  const auto child = scene.CreateEntity("Child");

  Check(scene.SetParent(child, parent), "Assign parent to child");
  Check(scene.GetParent(child) == parent, "Retrieve child's parent");

  const auto children = scene.GetChildren(parent);

  Check(children.size() == 1, "Parent has one child");
  Check(children[0] == child, "Parent returns the correct child");
  Check(scene.IsDescendantOf(child, parent), "Child is a descendant of parent");
  Check(!scene.IsDescendantOf(parent, child),
        "Parent is not a descendant of child");
}

void TestReparenting() {
  Aether::Scene scene;

  const auto firstParent = scene.CreateEntity("FirstParent");
  const auto secondParent = scene.CreateEntity("SecondParent");
  const auto child = scene.CreateEntity("Child");

  Check(scene.SetParent(child, firstParent), "Initially parent child");
  Check(scene.SetParent(child, secondParent), "Reparent child");

  Check(scene.GetParent(child) == secondParent, "Child references new parent");
  Check(scene.GetChildren(firstParent).empty(),
        "Old parent no longer has child");

  const auto children = scene.GetChildren(secondParent);

  Check(children.size() == 1 && children[0] == child,
        "New parent contains child");
}

void TestRemoveParent() {
  Aether::Scene scene;

  const auto parent = scene.CreateEntity("Parent");
  const auto child = scene.CreateEntity("Child");

  Check(scene.SetParent(child, parent), "Parent child before detaching");
  Check(scene.RemoveParent(child), "Remove child's parent");

  Check(!scene.GetParent(child).IsValid(), "Detached child is a root");
  Check(scene.GetChildren(parent).empty(), "Parent no longer contains child");
}

void TestCyclePrevention() {
  Aether::Scene scene;

  const auto root = scene.CreateEntity("Root");
  const auto child = scene.CreateEntity("Child");
  const auto grandchild = scene.CreateEntity("Grandchild");

  Check(scene.SetParent(child, root), "Create first hierarchy relationship");
  Check(scene.SetParent(grandchild, child),
        "Create second hierarchy relationship");

  Check(!scene.SetParent(root, grandchild), "Reject cycle creation");
  Check(scene.GetParent(root) == Aether::Entity{},
        "Root remains unparented after rejected cycle");
}

void TestSelfParentingPrevention() {
  Aether::Scene scene;

  const auto entity = scene.CreateEntity("Entity");

  Check(!scene.SetParent(entity, entity), "Reject self-parenting");
  Check(!scene.GetParent(entity).IsValid(), "Entity remains a root");
}

void TestCrossSceneParenting() {
  Aether::Scene firstScene;
  Aether::Scene secondScene;

  const auto child = firstScene.CreateEntity("Child");
  const auto foreignParent = secondScene.CreateEntity("ForeignParent");

  Check(!firstScene.SetParent(child, foreignParent),
        "Reject parent from another scene");

  Check(!firstScene.GetParent(child).IsValid(),
        "Child remains unparented after rejected operation");
}

void TestRecursiveDestruction() {
  Aether::Scene scene;

  const auto root = scene.CreateEntity("Root");
  const auto child = scene.CreateEntity("Child");
  const auto grandchild = scene.CreateEntity("Grandchild");
  const auto unrelated = scene.CreateEntity("Unrelated");

  Check(scene.SetParent(child, root), "Create root-child relationship");
  Check(scene.SetParent(grandchild, child),
        "Create child-grandchild relationship");

  scene.DestroyEntity(root);

  Check(!root.IsValid(), "Root is destroyed");
  Check(!child.IsValid(), "Child is recursively destroyed");
  Check(!grandchild.IsValid(), "Grandchild is recursively destroyed");
  Check(unrelated.IsValid(), "Unrelated entity survives");
  Check(scene.GetEntityCount() == 1,
        "Entity count after recursive destruction");
}

} // namespace

int main() {
  TestEntityCreation();
  TestParentChildRelationship();
  TestReparenting();
  TestRemoveParent();
  TestCyclePrevention();
  TestSelfParentingPrevention();
  TestCrossSceneParenting();
  TestRecursiveDestruction();

  std::cout << "\n================================\n";
  std::cout << "Tests run: " << testsRun << '\n';
  std::cout << "Failures:  " << failures << '\n';
  std::cout << "================================\n";

  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
