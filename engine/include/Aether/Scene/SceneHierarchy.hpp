#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace Aether {

class Scene;

// Store the parent child relationship between entities and a scene.
//
// This class is owned and managed by Scene. It does not store entity
// components or transforms; those remain part of the ECS registry.
class SceneHierarchy {
private:
  friend class Scene;

  using EntityID = std::uint64_t;

  // Represents one entity's position in the hierarchy.
  struct Node {
    // ID of the parent entity.
    // A value of 0 indicates that this entity is a root.
    EntityID parent{0};

    // IDs of this entity's direct children.
    std::vector<EntityID> children;
  };

  // Registers a newly created entity in the hierarchy.
  bool RegisterEntity(EntityID entityID);

  // Removes an entity from the hierarchy.
  bool UnregisterEntity(EntityID entityID);

  // Checks whether an entity is registered.
  bool Contains(EntityID entityID) const;

  // Assigns an entity to a new parent.
  bool SetParent(EntityID childID, EntityID parentID);

  // Removes the current parent relationship.
  bool RemoveParent(EntityID childID);

  // Returns the parent ID, or 0 if the entity is a root.
  EntityID GetParent(EntityID entityID) const;

  // Returns the direct children of an entity.
  std::vector<EntityID> GetChildren(EntityID entityID) const;

  // Checks whether an entity is a descendant of another entity.
  bool IsDescendantOf(EntityID entityID, EntityID ancestorID) const;

  // All hierarchy nodes, indexed by stable entity ID.
  std::unordered_map<EntityID, Node> m_Nodes;
};

} // namespace Aether
