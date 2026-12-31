#include "Aether/Math/Transform.hpp"
#include <Aether/Renderer/Mesh.hpp>
#include <Aether/Renderer/PrimitiveGenerator.hpp>
#include <Aether/Scene/Entity.hpp>
#include <Aether/Scene/Scene.hpp>
#include <entt/entity/fwd.hpp>

#include <Aether/Scene/Components/ActiveComponent.hpp>
#include <Aether/Scene/Components/IDComponent.hpp>
#include <Aether/Scene/Components/NameComponent.hpp>
#include <Aether/Scene/Components/TransformComponent.hpp>

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/norm.hpp>

#include <cmath>
#include <cstdint>

namespace Aether {

// Creates an Entity and attaches its fundamental components.
Entity Scene::CreateEntity(const std::string &name) {
  // EnTT generates a handle containing an entity identifier
  // and a version number to help detect stale handles.
  const entt::entity handle = m_Registry.create();

  // Use the next stable entity ID.
  const std::uint64_t entityID = m_NextEntityID;

  // Attach the components that every newly created Aether entity needs.
  m_Registry.emplace<IDComponent>(handle, entityID);
  m_Registry.emplace<NameComponent>(handle, name);
  m_Registry.emplace<TransformComponent>(handle);
  m_Registry.emplace<ActiveComponent>(handle);

  // Register the entity in the scene hierarchy.
  if (!m_Hierarchy.RegisterEntity(entityID)) {
    std::cerr << "[Scene] Failed to register entity " << entityID
              << " in the scene hierarchy. "
              << "Rolling back entity creation.\n";

    m_Registry.destroy(handle);
    return {};
  }

  // Commit the entity creation only after successful registration.
  ++m_NextEntityID;
  ++m_EntityCount;

  std::cout << "[Scene] Created entity: " << name << " (ID: " << entityID
            << ")\n";

  // Return an Aether Entity wrapper referencing this registry.
  return Entity{handle, &m_Registry};
}

// Destroy and entity and removes all its components.
void Scene::DestroyEntity(Entity entity) {
  // Validate the requested entity.
  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    throw std::invalid_argument(
        "[Scene] Cannot destroy an invalid entity or an entity "
        "belonging to another Scene.");
  }

  if (!entity.HasComponent<IDComponent>()) {
    throw std::runtime_error(
        "[Scene] Cannot destroy entity: IDComponent is missing.");
  }

  const std::uint64_t rootID = entity.GetComponent<IDComponent>().id;

  if (rootID == 0 || !m_Hierarchy.Contains(rootID)) {
    throw std::runtime_error(
        "[Scene] Cannot destroy entity: invalid or unregistered entity ID.");
  }

  // Store entities in post-order:
  // children first, followed by their parents.
  std::vector<Entity> destructionOrder;

  // Detect cycles and duplicate references during traversal.
  std::unordered_set<std::uint64_t> visited;

  // Recursively collect the complete subtree.
  const auto collectSubtree = [&](const auto &self, Entity current) -> bool {
    if (!current.IsValid() || current.m_Registry != &m_Registry ||
        !current.HasComponent<IDComponent>()) {
      std::cerr << "[Scene] DestroyEntity failed: invalid entity "
                << "encountered during hierarchy traversal.\n";
      return false;
    }

    const std::uint64_t currentID = current.GetComponent<IDComponent>().id;

    if (currentID == 0 || !m_Hierarchy.Contains(currentID)) {
      std::cerr << "[Scene] DestroyEntity failed: entity ID " << currentID
                << " is not registered in the hierarchy.\n";
      return false;
    }

    if (!visited.insert(currentID).second) {
      std::cerr << "[Scene] DestroyEntity failed: cycle or duplicate "
                << "reference detected at entity ID " << currentID << ".\n";
      return false;
    }

    // Copy the child list because hierarchy storage may change
    // during the later destruction phase.
    const std::vector<std::uint64_t> childIDs =
        m_Hierarchy.GetChildren(currentID);

    for (const std::uint64_t childID : childIDs) {
      Entity child = FindEntityByID(childID);

      if (!child.IsValid()) {
        std::cerr << "[Scene] DestroyEntity failed: could not resolve "
                  << "child entity ID " << childID << ".\n";
        return false;
      }

      // Verify that the child's parent reference is consistent.
      if (m_Hierarchy.GetParent(childID) != currentID) {
        std::cerr << "[Scene] DestroyEntity failed: inconsistent "
                  << "parent-child relationship for entity ID " << childID
                  << ".\n";
        return false;
      }

      if (!self(self, child)) {
        return false;
      }
    }

    // Add the current entity after all its descendants.
    destructionOrder.push_back(current);
    return true;
  };

  // Phase 1: Validate and collect the complete subtree.
  if (!collectSubtree(collectSubtree, entity)) {
    throw std::runtime_error(
        "[Scene] Entity destruction aborted due to an invalid hierarchy.");
  }

  // Phase 2: Unregister and destroy descendants before parents.
  for (Entity current : destructionOrder) {
    const std::uint64_t currentID = current.GetComponent<IDComponent>().id;

    if (!m_Hierarchy.UnregisterEntity(currentID)) {
      std::cerr << "[Scene] CRITICAL: Failed to unregister entity ID "
                << currentID << " during recursive destruction.\n";

      throw std::runtime_error(
          "[Scene] Recursive destruction failed during hierarchy "
          "unregistration. Scene consistency may be compromised.");
    }

    m_Registry.destroy(current.m_Handle);

    --m_EntityCount;

    std::cout << "[Scene] Destroyed entity ID: " << currentID << '\n';
  }

  std::cout << "[Scene] Recursive destruction completed. "
            << "Destroyed " << destructionOrder.size()
            << " entities, including the requested entity.\n";
}

Entity Scene::CreatePrimitive(PrimitiveType type,
                              const PrimitiveParameters &parameters,
                              const std::string &name) {
  // Generate the primitive's mesh geometry.
  std::shared_ptr<Mesh> mesh = PrimitiveGenerator::Generate(type, parameters);

  if (!mesh) {
    std::cerr << "[Scene] Failed to generate primitive mesh for entity: "
              << name << '\n';
    return {};
  }

  if (!mesh->IsValid()) {
    std::cerr << "[Scene] Generated invalid mesh for entity: " << name << '\n';
    return {};
  }

  // Create an entity with its fundamental scene components.
  Entity entity = CreateEntity(name);

  if (!entity.IsValid()) {
    std::cerr << "[Scene] Failed to create entity: " << name << '\n';
    return {};
  }

  // Associate the generated geometry with the entity.
  entity.AddComponent<MeshComponent>(std::move(mesh));

  std::cout << "[Scene] Created primitive entity: " << name << '\n';

  return entity;
}

std::vector<Entity> Scene::GetEntities() {
  std::vector<Entity> entities;
  entities.reserve(m_EntityCount);

  // Iterate over every entity in the registry.
  for (entt::entity handle : m_Registry.storage<entt::entity>()) {
    entities.push_back(Entity{handle, &m_Registry});
  }

  return entities;
}

Entity Scene::FindEntityByID(std::uint64_t entityID) {
  if (entityID == 0) {
    std::cerr << "[Scene] Cannot find entity: ID 0 is invalid.\n";
    return {};
  }

  const auto view = m_Registry.view<IDComponent>();

  for (entt::entity handle : view) {
    if (view.get<IDComponent>(handle).id == entityID) {
      return Entity{handle, &m_Registry};
    }
  }

  std::cerr << "[Scene] Entity with ID " << entityID << " was not found.\n";

  return {};
}

bool Scene::GetWorldTransformMatrix(Entity entity, glm::mat4 &worldMatrix) {

  // Initialize the output to a known state.
  worldMatrix = glm::mat4{1.0f};

  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    std::cerr << "[Scene] Cannot calculate world transform: "
              << "entity is invalid or belongs to another Scene.\n";
    return false;
  }

  if (!entity.HasComponent<IDComponent>() ||
      !entity.HasComponent<TransformComponent>()) {
    std::cerr << "[Scene] Cannot calculate world transform: "
              << "entity is missing required components.\n";
    return false;
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

  if (entityID == 0 || !m_Hierarchy.Contains(entityID)) {
    std::cerr << "[Scene] Cannot calculate world transform: "
              << "entity ID " << entityID
              << " is not registered in the hierarchy.\n";
    return false;
  }

  // Begin with the entity's local transformation.
  worldMatrix =
      entity.GetComponent<TransformComponent>().transform.GetModelMatrix();

  Entity currentEntity = entity;

  // Track visited entities to detect corrupted hierarchy cycles.
  std::unordered_set<std::uint64_t> visitedEntities;
  visitedEntities.insert(entityID);

  while (true) {
    const std::uint64_t currentID =
        currentEntity.GetComponent<IDComponent>().id;

    const std::uint64_t parentID = m_Hierarchy.GetParent(currentID);

    if (parentID == 0) {
      break;
    }

    if (!visitedEntities.insert(parentID).second) {
      std::cerr << "[Scene] Hierarchy cycle detected while calculating "
                << "world transform for entity ID " << entityID << ".\n";

      worldMatrix = glm::mat4{1.0f};
      return false;
    }

    Entity parent = FindEntityByID(parentID);

    if (!parent.IsValid()) {
      std::cerr << "[Scene] Broken hierarchy: parent entity " << parentID
                << " could not be found while calculating "
                << "world transform for entity ID " << entityID << ".\n";

      worldMatrix = glm::mat4{1.0f};
      return false;
    }

    if (!parent.HasComponent<TransformComponent>() ||
        !parent.HasComponent<IDComponent>()) {
      std::cerr << "[Scene] Parent entity " << parentID
                << " is missing required transform or ID components.\n";

      worldMatrix = glm::mat4{1.0f};
      return false;
    }

    const glm::mat4 parentLocalMatrix =
        parent.GetComponent<TransformComponent>().transform.GetModelMatrix();

    worldMatrix = parentLocalMatrix * worldMatrix;

    currentEntity = parent;
  }

  return true;
}

bool Scene::SetLocalTransformFromMatrix(Entity entity,
                                        const glm::mat4 &matrix) {

  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    std::cerr << "[Scene] Cannot apply transform matrix: "
              << "entity is invalid or belongs to another Scene.\n";
    return false;
  }

  if (!entity.HasComponent<TransformComponent>()) {
    std::cerr << "[Scene] Cannot apply transform matrix: "
              << "entity is missing TransformComponent.\n";
    return false;
  }

  Transform newTransform;

  if (!DecomposeTransformMatrix(matrix, newTransform)) {
    std::cerr << "[Scene] Cannot apply transform matrix to entity ID "
              << entity.GetComponent<IDComponent>().id << ".\n";
    return false;
  }

  entity.GetComponent<TransformComponent>().transform = newTransform;

  return true;
}

bool Scene::SetParent(Entity child, Entity parent,
                      bool preserveWorldTransform) {
  // Validate the child
  if (child.m_Registry != &m_Registry || !child.IsValid()) {
    std::cerr << "[Scene] SetParent failed: child is invalid "
              << "or belongs to another Scene.\n";
    return false;
  }

  // Validate the parent.
  if (parent.m_Registry != &m_Registry || !parent.IsValid()) {
    std::cerr << "[Scene] SetParent failed: parent is invalid "
              << "or belongs to another Scene.\n";
    return false;
  }

  // Validate required components.
  if (!child.HasComponent<IDComponent>() ||
      !child.HasComponent<TransformComponent>() ||
      !parent.HasComponent<IDComponent>() ||
      !parent.HasComponent<TransformComponent>()) {
    std::cerr << "[Scene] SetParent failed: child or parent "
              << "is missing required components.\n";
    return false;
  }

  const std::uint64_t childID = child.GetComponent<IDComponent>().id;
  const std::uint64_t parentID = parent.GetComponent<IDComponent>().id;

  // Validate hierarchy registration.
  if (!m_Hierarchy.Contains(childID) || !m_Hierarchy.Contains(parentID)) {
    std::cerr << "[Scene] SetParent failed: child or parent "
              << "is not registered in the hierarchy.\n";
    return false;
  }

  // Prevent self-parenting.
  if (childID == parentID) {
    std::cerr << "[Scene] SetParent failed: an entity cannot "
              << "be parented to itself. Entity ID: " << childID << ".\n";
    return false;
  }

  // Prevent hierarchy cycles.
  if (m_Hierarchy.IsDescendantOf(parentID, childID)) {
    std::cerr << "[Scene] SetParent failed: parenting entity " << childID
              << " to entity " << parentID
              << " would create a hierarchy cycle.\n";
    return false;
  }

  const std::uint64_t oldParentID = m_Hierarchy.GetParent(childID);

  if (oldParentID == parentID) {
    return true;
  }

  glm::mat4 newLocalMatrix{1.0f};

  if (preserveWorldTransform) {
    // Calculate the child's current world transform.
    glm::mat4 oldWorldMatrix{1.0f};

    if (!GetWorldTransformMatrix(child, oldWorldMatrix)) {
      std::cerr << "[Scene] SetParent failed: could not calculate "
                << "the child's current world transform.\n";
      return false;
    }

    // Calculate the new parent's world matrix
    glm::mat4 parentWorldMatrix{1.0f};

    if (!GetWorldTransformMatrix(parent, parentWorldMatrix)) {
      std::cerr << "[Scene] SetParent failed: could not calculate "
                << "the new parent's world transform.\n";
      return false;
    }

    // A singular parent matrix cannot be inverted.
    const float determinant = glm::determinant(parentWorldMatrix);

    constexpr float epsilon = 0.000001f;

    if (!std::isfinite(determinant) || std::abs(determinant) < epsilon) {
      std::cerr << "[Scene] SetParent failed: new parent has a "
                << "non-invertible world transform. Parent ID: " << parentID
                << ".\n";
      return false;
    }

    // Calculate the child's new local transform.
    newLocalMatrix = glm::inverse(parentWorldMatrix) * oldWorldMatrix;
  }

  // Save the old local transform for rollback.
  const Transform oldLocalTransform =
      child.GetComponent<TransformComponent>().transform;

  // Update the structural hierarchy.
  if (!m_Hierarchy.SetParent(childID, parentID)) {
    std::cerr << "[Scene] SetParent failed: hierarchy update "
              << "was unsuccesful.\n";
    return false;
  }

  // Apply the new new local transform when preserving world space.
  if (preserveWorldTransform &&
      !SetLocalTransformFromMatrix(child, newLocalMatrix)) {
    // Restore the previous hierarchy relationship.
    bool rollbackSuccessful = false;

    if (oldParentID == 0) {
      rollbackSuccessful = m_Hierarchy.RemoveParent(childID);
    } else {
      rollbackSuccessful = m_Hierarchy.SetParent(childID, oldParentID);
    }

    // Restore the original local transform.
    child.GetComponent<TransformComponent>().transform = oldLocalTransform;
    if (!rollbackSuccessful) {
      std::cerr << "[Scene] CRITICAL: SetParent rollback failed "
                << "for entity ID " << childID << ". "
                << "Hierarchy consistency may be compromised.\n";
    }

    std::cerr << "[Scene] SetParent failed: could not apply "
              << "the calculated local transform.\n";

    return false;
  }

  std::cout << "[Scene] Parent relationship updated: entity " << childID
            << " -> " << parentID << ".\n";

  return true;
}

bool Scene::RemoveParent(Entity child, bool preserveWorldTransform) {

  // Validate the child entity.
  if (child.m_Registry != &m_Registry || !child.IsValid()) {
    std::cerr << "[Scene] RemoveParent failed: entity is invalid "
              << "or belongs to another Scene.\n";
    return false;
  }

  // Validate required components.
  if (!child.HasComponent<IDComponent>() ||
      !child.HasComponent<TransformComponent>()) {
    std::cerr << "[Scene] RemoveParent failed: entity is missing "
              << "required components.\n";
    return false;
  }

  const std::uint64_t childID = child.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(childID)) {
    std::cerr << "[Scene] RemoveParent failed: entity ID " << childID
              << " is not registered in the hierarchy.\n";
    return false;
  }

  const std::uint64_t parentID = m_Hierarchy.GetParent(childID);

  // Already a root entity.
  if (parentID == 0) {
    return true;
  }

  glm::mat4 worldMatrix{1.0f};

  if (preserveWorldTransform) {
    if (!GetWorldTransformMatrix(child, worldMatrix)) {
      std::cerr << "[Scene] RemoveParent failed: could not calculate "
                << "the entity's world transform.\n";
      return false;
    }
  }

  // Save the original local transform for rollback.
  const Transform oldLocalTransform =
      child.GetComponent<TransformComponent>().transform;

  // Remove the structural relationship.
  if (!m_Hierarchy.RemoveParent(childID)) {
    std::cerr << "[Scene] RemoveParent failed: hierarchy update "
              << "was unsuccessful for entity ID " << childID << ".\n";
    return false;
  }

  // As a root entity, its local transform becomes its world transform.
  if (preserveWorldTransform &&
      !SetLocalTransformFromMatrix(child, worldMatrix)) {

    // Restore the original parent relationship.
    const bool rollbackSuccessful = m_Hierarchy.SetParent(childID, parentID);

    // Restore the original local transform.
    child.GetComponent<TransformComponent>().transform = oldLocalTransform;

    if (!rollbackSuccessful) {
      std::cerr << "[Scene] CRITICAL: RemoveParent rollback failed "
                << "for entity ID " << childID << ". "
                << "Hierarchy consistency may be compromised.\n";
    }

    std::cerr << "[Scene] RemoveParent failed: could not apply "
              << "the calculated world transform.\n";

    return false;
  }

  std::cout << "[Scene] Removed parent relationship from entity " << childID
            << ".\n";

  return true;
}

Entity Scene::GetParent(Entity entity) {
  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    std::cerr << "[Scene] GetParent failed: entity is invalid "
              << "or belongs to another Scene.\n";
    return {};
  }

  if (!entity.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] GetParent failed: entity is missing IDComponent.\n";
    return {};
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(entityID)) {
    std::cerr << "[Scene] GetParent failed: entity ID " << entityID
              << " is not registered in the Hierarchy.\n";
    return {};
  }

  const std::uint64_t parentID = m_Hierarchy.GetParent(entityID);

  // Root entities have no parent.
  if (parentID == 0) {
    return {};
  }

  Entity parent = FindEntityByID(parentID);

  if (!parent.IsValid()) {
    std::cerr << "[Scene] GetParent failed: parent entity " << parentID
              << " could not be resolved.\n";
    return {};
  }

  return parent;
}

std::vector<Entity> Scene::GetChildren(Entity entity) {
  std::vector<Entity> children;

  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    std::cerr << "[Scene] GetChildren failed: entity is invalid "
              << "or belongs to another Scene.\n";
    return children;
  }

  if (!entity.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] GetChildren failed: entity is missing IDComponent.\n";
    return children;
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(entityID)) {
    std::cerr << "[Scene] GetChildren failed: entity ID " << entityID
              << " is not registered in the hierarchy.\n";
    return children;
  }

  const std::vector<std::uint64_t> childIDs = m_Hierarchy.GetChildren(entityID);

  children.reserve(childIDs.size());

  for (const std::uint64_t childID : childIDs) {
    Entity child = FindEntityByID(childID);

    if (!child.IsValid()) {
      std::cerr << "[Scene] GetChildren detected an invalid child "
                << "reference: " << childID << ".\n";
      continue;
    }

    children.push_back(child);
  }

  return children;
}

std::vector<Entity> Scene::GetRootEntities() {
  std::vector<Entity> roots;

  // Get root EntityIDs in their stored hierarchy order.
  roots.reserve(m_EntityCount);

  for (const std::uint64_t entityID : m_Hierarchy.GetRootEntities()) {
    Entity entity = FindEntityByID(entityID);

    if (!entity.IsValid()) {
      std::cerr << "[Scene] GetRootEntities: Could not resolve "
                << "root entity ID " << entityID << ".\n";
      continue;
    }

    roots.push_back(entity);
  }

  return roots;
}

bool Scene::MoveEntityBefore(Entity entity, Entity target) {
  // Validate both entities.
  if (entity.m_Registry != &m_Registry || !entity.IsValid() ||
      target.m_Registry != &m_Registry || !target.IsValid()) {
    std::cerr << "[Scene] MoveEntityBefore failed: invalid entity "
              << "or entity belongs to another Scene.\n";
    return false;
  }

  // Validate ID components.
  if (!entity.HasComponent<IDComponent>() ||
      !target.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] MoveEntityBefore failed: missing IDComponent.\n";
    return false;
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;
  const std::uint64_t targetID = target.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(entityID) || !m_Hierarchy.Contains(targetID)) {
    std::cerr << "[Scene] MoveEntityBefore failed: entity is not "
              << "registered in the hierarchy.\n";
    return false;
  }

  return m_Hierarchy.MoveBefore(entityID, targetID);
}

bool Scene::MoveEntityAfter(Entity entity, Entity target) {
  // Validate both entities.
  if (entity.m_Registry != &m_Registry || !entity.IsValid() ||
      target.m_Registry != &m_Registry || !target.IsValid()) {
    std::cerr << "[Scene] MoveEntityAfter failed: invalid entity "
              << "or entity belongs to another Scene.\n";
    return false;
  }

  // Validate ID components.
  if (!entity.HasComponent<IDComponent>() ||
      !target.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] MoveEntityAfter failed: missing IDComponent.\n";
    return false;
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;
  const std::uint64_t targetID = target.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(entityID) || !m_Hierarchy.Contains(targetID)) {
    std::cerr << "[Scene] MoveEntityAfter failed: entity is not "
              << "registered in the hierarchy.\n";
    return false;
  }

  return m_Hierarchy.MoveAfter(entityID, targetID);
}

Entity Scene::FindChild(Entity parent, const std::string &name) {
  if (name.empty()) {
    std::cerr << "[Scene] FindChild failed: child name cannot be empty.\n";
    return {};
  }

  if (parent.m_Registry != &m_Registry || !parent.IsValid()) {
    std::cerr << "[Scene] FindChild failed: parent is invalid "
              << "or belongs to another Scene.\n";
    return {};
  }

  if (!parent.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] FindChild failed: parent is missing IDComponent.\n";
    return {};
  }

  const std::vector<Entity> children = GetChildren(parent);

  for (const Entity child : children) {
    if (!child.HasComponent<NameComponent>()) {
      std::cerr << "[Scene] FindChild encountered a child without "
                << "NameComponent.\n";
      continue;
    }

    if (child.GetComponent<NameComponent>().name == name) {
      return child;
    }
  }

  return {};
}

bool Scene::IsDescendantOf(Entity entity, Entity ancestor) {
  if (entity.m_Registry != &m_Registry || !entity.IsValid()) {
    std::cerr << "[Scene] IsDescendantOf failed: entity is invalid "
              << "or belongs to another Scene.\n";
    return false;
  }

  if (ancestor.m_Registry != &m_Registry || !ancestor.IsValid()) {
    std::cerr << "[Scene] IsDescendantOf failed: ancestor is invalid "
              << "or belongs to another Scene.\n";
    return false;
  }

  if (!entity.HasComponent<IDComponent>() ||
      !ancestor.HasComponent<IDComponent>()) {
    std::cerr << "[Scene] IsDescendantOf failed: required IDComponent "
              << "is missing.\n";
    return false;
  }

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

  const std::uint64_t ancestorID = ancestor.GetComponent<IDComponent>().id;

  if (!m_Hierarchy.Contains(entityID) || !m_Hierarchy.Contains(ancestorID)) {
    std::cerr << "[Scene] IsDescendantOf failed: entity or ancestor "
              << "is not registered in the hierarchy.\n";
    return false;
  }

  return m_Hierarchy.IsDescendantOf(entityID, ancestorID);
}

bool Scene::DecomposeTransformMatrix(const glm::mat4 &matrix,
                                     Transform &result) const {

  constexpr float epsilon = 0.0001f;

  glm::vec3 scale{1.0f};
  glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
  glm::vec3 translation{0.0f};
  glm::vec3 skew{0.0f};
  glm::vec4 perspective{0.0f};

  if (!glm::decompose(matrix, scale, orientation, translation, skew,
                      perspective)) {
    std::cerr << "[Scene] Transform decomposition failed: "
              << "matrix could not be decomposed.\n";
    return false;
  }

  if (glm::length2(skew) > epsilon ||
      glm::length2(glm::vec3(perspective.x, perspective.y, perspective.z)) >
          epsilon ||
      std::abs(perspective.w - 1.0f) > epsilon) {
    std::cerr << "[Scene] Transform decomposition failed: "
              << "matrix contains unsupported shear or perspective.\n";
    return false;
  }

  if (glm::length2(orientation) < epsilon) {
    std::cerr << "[Scene] Transform decomposition failed: "
              << "invalid rotation quaternion.\n";
    return false;
  }

  // Construct a temporary result. The caller's transform is
  // modified only after all validation succeeds.
  Transform candidate;
  candidate.position = translation;
  candidate.scale = scale;
  candidate.SetRotationQuaternion(glm::normalize(orientation));

  result = candidate;
  return true;
}

} // namespace Aether
