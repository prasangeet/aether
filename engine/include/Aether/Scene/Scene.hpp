#pragma once

#include <Aether/Math/Transform.hpp>
#include <Aether/Renderer/PrimitiveGenerator.hpp>
#include <Aether/Scene/Components/MeshComponent.hpp>
#include <Aether/Scene/Entity.hpp>
#include <Aether/Scene/SceneHierarchy.hpp>
#include <cstddef>
#include <glm/mat4x4.hpp>
#include <string>
#include <vector>

namespace Aether {

class Scene {
public:
  Scene() = default;
  ~Scene() = default;

  // A Scene owns its registry. Copying or moving it would invalidate
  // Entity handles that refer to the registry's current address.
  Scene(const Scene &) = delete;
  Scene &operator=(const Scene &) = delete;
  Scene(Scene &&) = delete;
  Scene &operator=(Scene &&) = delete;

  // Creates an entity and attaches its fundamental components.
  Entity CreateEntity(const std::string &name = "Entity");

  // Destroy's an entity and all its components.
  void DestroyEntity(Entity entity);

  // Returns the number of living entities in the scene.
  // Returns the number of living entities in this scene.
  std::size_t GetEntityCount() const { return m_EntityCount; }

  Entity CreatePrimitive(PrimitiveType type,
                         const PrimitiveParameters &parameters = {},
                         const std::string &name = "Primitive");

  // Returns handles to all currently living entities in this Scene.
  std::vector<Entity> GetEntities();

  // Assigns a parent to an entity.
  // Preserves the entity's world transform by default.
  bool SetParent(Entity child, Entity parent,
                 bool preserveWorldTransform = true);

  // Removes the entity's parent relationship.
  // Preserves the entity's world transform by default.
  bool RemoveParent(Entity child, bool preserveWorldTransform = true);

  // Returns the entity's parent.
  // Returns an invalid Entity if the entity is a root.
  Entity GetParent(Entity entity);

  // Returns the entity's direct children.
  std::vector<Entity> GetChildren(Entity entity);

  // Returns all the root entities in hierarchy display order.
  std::vector<Entity> GetRootEntities();

  // Moves an entity immediately before another sibling.
  bool MoveEntityBefore(Entity entity, Entity target);

  // Moves an entity immediately after another sibling.
  bool MoveEntityAfter(Entity entity, Entity target);

  // Finds a direct child by its NameComponent.
  // Returns an invalid Entity if no matching child exists.
  Entity FindChild(Entity parent, const std::string &name);

  // Checks whether an entity is a descendant of another entity.
  bool IsDescendantOf(Entity entity, Entity ancestor);

  // Calculates an entity's world transformation matrix.
  // Returns false if the entity or its hierarchy is invalid.
  bool GetWorldTransformMatrix(Entity entity, glm::mat4 &worldMatrix);

  // Applies a matrix as an entity's local TRS transform.
  // Returns false if the matrix cannot be represented as TRS.
  bool SetLocalTransformFromMatrix(Entity entity, const glm::mat4 &matrix);

private:
  entt::registry m_Registry;
  SceneHierarchy m_Hierarchy;

  // IDs are unique within this Scene and remain unchanged
  // during the lifetime of their corresponding entities.
  std::uint64_t m_NextEntityID{1};

  // Tracks the number of currently living entities in this scene.
  std::size_t m_EntityCount{0};

  // Finds an entity using its stable Scene ID.
  Entity FindEntityByID(std::uint64_t entityID);

  // Converts a matrix into a TRS Transform without modifying an entity.
  // Returns false if the matrix cannot be represented as TRS.
  bool DecomposeTransformMatrix(const glm::mat4 &matrix,
                                Transform &result) const;
};

} // namespace Aether
