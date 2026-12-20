#include <Aether/Scene/SceneHierarchy.hpp>

#include <algorithm>
#include <iostream>
#include <linux/limits.h>

namespace Aether {

bool SceneHierarchy::RegisterEntity(EntityID entityID) {
  if (entityID == 0) {
    std::cerr << "[SceneHierarchy] Cannot register entity with ID 0. "
              << "ID 0 is reserved for root entities.\n";
    return false;
  }

  if (Contains(entityID)) {
    std::cerr << "[SceneHierarchy] Cannot register entity " << entityID
              << ": entity is already registered.\n";
    return false;
  }

  const auto [it, inserted] = m_Nodes.emplace(entityID, Node{});

  if (!inserted) {
    std::cerr << "[SceneHierarchy] Failed to register entity. " << entityID
              << ": insertion was unsuccessful.\n";
    return false;
  }

  return true;
}

bool SceneHierarchy::UnregisterEntity(EntityID entityID) {
  if (entityID == 0) {
    std::cerr << "[SceneHierarchy] Cannot unregister entity ID 0.\n";
    return false;
  }

  auto nodeIt = m_Nodes.find(entityID);

  if (nodeIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot register entity " << entityID
              << ": entity is not registered.\n";
    return false;
  }

  const EntityID parentID = nodeIt->second.parent;

  // Validate the parent reference before modifying the hierarchy
  if (parentID != 0 && !Contains(parentID)) {
    std::cerr << "[SceneHierarchy] Entity " << entityID
              << " references missing parent " << parentID
              << ". Hierarchy consistency check failed.\n";
    return false;
  }

  // Remove this entity from its parent's children.
  if (parentID != 0) {
    auto parentIt = m_Nodes.find(parentID);
    auto &siblings = parentIt->second.children;

    const auto childIt = std::find(siblings.begin(), siblings.end(), entityID);

    if (childIt == siblings.end()) {
      std::cerr << "[SceneHierarchy] Entity" << entityID
                << " references parent " << parentID
                << ", but the parent does not reference this child. "
                << "Hierarchy consistency check failed.\n";
      return false;
    }

    siblings.erase(std::remove(siblings.begin(), siblings.end(), entityID),
                   siblings.end());
  }

  // Promote children to roots.
  for (EntityID childID : nodeIt->second.children) {
    auto childIt = m_Nodes.find(childID);

    if (childIt == m_Nodes.end()) {
      std::cerr << "[SceneHierarchy] Entity " << entityID
                << " contains an invalid child reference: " << childID << '\n';

      // This indicates an internal hierarchy consistency issue.
      // Do not silently continue with potentially corrupted data.
      return false;
    }

    if (childIt->second.parent != entityID) {
      std::cerr << "[SceneHierarchy] Child " << childID
                << " has an inconsistency parent renference. "
                << "Expected " << entityID << ", got " << childIt->second.parent
                << "." << '\n';

      return false;
    }
  }

  // All references have been validated. Perform the mutation.
  for (EntityID childID : nodeIt->second.children) {
    m_Nodes.at(childID).parent = 0;
  }

  m_Nodes.erase(nodeIt);

  return true;
}

bool SceneHierarchy::Contains(EntityID entityID) const {
  return entityID != 0 && m_Nodes.find(entityID) != m_Nodes.end();
}

bool SceneHierarchy::SetParent(EntityID childID, EntityID parentID) {
  if (childID == 0 || parentID == 0) {
    std::cerr
        << "[SceneHierarchy] Cannot set parent: entity IDs must be non-zero.\n";
    return false;
  }

  if (childID == parentID) {
    std::cerr << "[SceneHierarchy] Cannot parent entity " << childID
              << " to itself.\n";
    return false;
  }

  auto childIt = m_Nodes.find(childID);
  auto parentIt = m_Nodes.find(parentID);

  if (childIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot set parent: child entity " << childID
              << " is not registered.\n";
    return false;
  }

  if (parentIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot set parent: parent entity "
              << parentID << " is not registered.\n";
    return false;
  }

  // Prevent cycles: the proposed parent must not already be
  // a descendant of the child.
  if (IsDescendantOf(parentID, childID)) {
    std::cerr << "[SceneHierarchy] Cannot parent entity " << childID
              << " to entity " << parentID
              << ": this would create a hierarchy cycle.\n";
    return false;
  }

  const EntityID oldParentID = childIt->second.parent;

  // The requested relationship already exists.
  if (oldParentID == parentID) {
    return true;
  }

  // Validate the existing relationship before changing it.
  if (oldParentID != 0) {
    auto oldParentIt = m_Nodes.find(oldParentID);

    if (oldParentIt == m_Nodes.end()) {
      std::cerr << "[SceneHierarchy] Cannot reparent entity " << childID
                << ": its existing parent " << oldParentID << " is missing.\n";
      return true;
    }

    const auto &oldChildren = oldParentIt->second.children;

    if (std::find(oldChildren.begin(), oldChildren.end(), childID) ==
        oldChildren.end()) {
      std::cerr << "[SceneHierarchy] Cannot reparent entity " << childID
                << ": existing parent-child relationship "
                << "is inconsistent.\n";
      return false;
    }
  }

  // Insert into the new parent's child list first.
  // If allocation fails, the existing relationship remains intact.
  parentIt->second.children.push_back(childID);

  // Remove the child from its previous parent's child list.
  if (oldParentID != 0) {
    auto &oldChildren = m_Nodes.at(oldParentID).children;

    oldChildren.erase(
        std::remove(oldChildren.begin(), oldChildren.end(), childID),
        oldChildren.end());
  }

  // Update the child's parent reference.
  childIt->second.parent = parentID;

  return true;
}

bool SceneHierarchy::RemoveParent(EntityID childID) {
  if (childID == 0) {
    std::cerr << "[SceneHierarchy] Cannot remove parent: entity ID is zero.\n";
    return false;
  }

  auto childIt = m_Nodes.find(childID);

  if (childIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot remove parent: entity " << childID
              << " is not registered.\n";
    return false;
  }

  const EntityID parentID = childIt->second.parent;

  if (parentID == 0) {
    return true;
  }

  auto parentIt = m_Nodes.find(parentID);

  if (parentIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot remove parent from entity " << childID
              << ": parent " << parentID << " is missing.\n";
    return false;
  }

  auto &children = parentIt->second.children;

  const auto childPosition =
      std::find(children.begin(), children.end(), childID);

  if (childPosition == children.end()) {
    std::cerr << "[SceneHierarchy] Cannot remove parent from entity " << childID
              << ": parent-child relationship is inconsistent.\n";
    return false;
  }

  children.erase(childPosition);
  childIt->second.parent = 0;

  return true;
}

SceneHierarchy::EntityID SceneHierarchy::GetParent(EntityID entityID) const {
  auto nodeIt = m_Nodes.find(entityID);

  if (nodeIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot get parent: entity " << entityID
              << " is not registered.\n";
    return 0;
  }

  return nodeIt->second.parent;
}

std::vector<SceneHierarchy::EntityID>
SceneHierarchy::GetChildren(EntityID entityID) const {
  auto nodeIt = m_Nodes.find(entityID);

  if (nodeIt == m_Nodes.end()) {
    std::cerr << "[SceneHierarchy] Cannot get children: entity " << entityID
              << " is not registered.\n";
    return {};
  }

  return nodeIt->second.children;
}

bool SceneHierarchy::IsDescendantOf(EntityID entityID,
                                    EntityID ancestorID) const {
  if (entityID == 0 || ancestorID == 0) {
    return false;
  }

  if (!Contains(entityID) || !Contains(ancestorID)) {
    return false;
  }

  EntityID currentID = entityID;

  while (currentID != 0) {
    auto nodeIt = m_Nodes.find(currentID);

    if (nodeIt == m_Nodes.end()) {
      std::cerr << "[SceneHierarchy] Broken parent chain detected "
                << "while checking entity " << entityID << ".\n";
      return false;
    }

    currentID = nodeIt->second.parent;

    if (currentID == ancestorID) {
      return true;
    }
  }

  return false;
}

} // namespace Aether
