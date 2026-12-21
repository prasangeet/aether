
#include <Aether/Scene/Components/IDComponent.hpp>
#include <Aether/Scene/Components/NameComponent.hpp>
#include <Aether/Scene/Entity.hpp>
#include <Aether/Scene/Scene.hpp>

#include <AetherEditor/UI/Panels/HierarchyPanel.hpp>

#include <IconsFontAwesome6.h>
#include <imgui.h>

#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace Aether {

namespace {

constexpr const char *EntityDragPayload = "AETHER_HIERARCHY_ENTITY";

// ------------------------------------------------------------
// ENTITY SELECTION
// ------------------------------------------------------------

void SelectEntity(EditorContext &context, Entity entity) {
  if (entity.IsValid()) {
    context.selectedEntity = entity;
  }
}

// ------------------------------------------------------------
// ENTITY CREATION
// ------------------------------------------------------------

void CreatePrimitive(EditorContext &context, PrimitiveType type,
                     const std::string &name, Entity parent = {}) {

  if (context.scene == nullptr) {
    return;
  }

  Entity entity = context.scene->CreatePrimitive(type, {}, name);

  if (!entity.IsValid()) {
    std::cerr << "[HierarchyPanel] Failed to create primitive: " << name
              << '\n';
    return;
  }

  if (parent.IsValid()) {
    if (!context.scene->SetParent(entity, parent)) {
      std::cerr << "[HierarchyPanel] Failed to parent newly created "
                << "entity. Keeping it as a root.\n";
    }
  }

  SelectEntity(context, entity);
}

void CreateEmptyEntity(EditorContext &context, Entity parent = {}) {

  if (context.scene == nullptr) {
    return;
  }

  Entity entity = context.scene->CreateEntity("GameObject");

  if (!entity.IsValid()) {
    std::cerr << "[HierarchyPanel] Failed to create GameObject.\n";
    return;
  }

  if (parent.IsValid()) {
    if (!context.scene->SetParent(entity, parent)) {
      std::cerr << "[HierarchyPanel] Failed to parent newly created "
                << "GameObject. Keeping it as a root.\n";
    }
  }

  SelectEntity(context, entity);
}

// ------------------------------------------------------------
// CREATE MENU
// ------------------------------------------------------------

void DrawCreateMenu(EditorContext &context, Entity parent = {}) {

  if (ImGui::MenuItem(ICON_FA_CUBE "  Empty GameObject")) {
    CreateEmptyEntity(context, parent);
  }

  if (ImGui::BeginMenu("3D Object")) {

    if (ImGui::MenuItem(ICON_FA_CUBE "  Cube")) {
      CreatePrimitive(context, PrimitiveType::Cube, "Cube", parent);
    }

    if (ImGui::MenuItem(ICON_FA_CUBE "  Cylinder")) {
      CreatePrimitive(context, PrimitiveType::Cylinder, "Cylinder", parent);
    }

    ImGui::EndMenu();
  }
}

// ------------------------------------------------------------
// RESOLVE ENTITY FROM STABLE ID
// ------------------------------------------------------------

Entity FindEntityByID(Scene &scene, std::uint64_t entityID) {

  if (entityID == 0) {
    return {};
  }

  for (const Entity &candidate : scene.GetEntities()) {

    if (!candidate.IsValid() || !candidate.HasComponent<IDComponent>()) {
      continue;
    }

    if (candidate.GetComponent<IDComponent>().id == entityID) {
      return candidate;
    }
  }

  return {};
}

// ------------------------------------------------------------
// ENTITY TREE
// ------------------------------------------------------------

void DrawEntityTree(EditorContext &context) {

  std::function<void(Entity)> drawEntity;

  drawEntity = [&](Entity entity) {
    if (!entity.IsValid() || !entity.HasComponent<NameComponent>() ||
        !entity.HasComponent<IDComponent>()) {
      return;
    }

    const std::string entityName = entity.GetComponent<NameComponent>().name;

    const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

    const std::vector<Entity> children = context.scene->GetChildren(entity);

    const bool hasChildren = !children.empty();
    const bool isSelected = context.selectedEntity == entity;

    // Use the stable entity ID for ImGui widget identity.
    const std::string idString = std::to_string(entityID);

    ImGui::PushID(idString.c_str());

    const std::string label = std::string(ICON_FA_CUBE "  ") + entityName;

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth |
                               ImGuiTreeNodeFlags_OpenOnArrow |
                               ImGuiTreeNodeFlags_OpenOnDoubleClick;

    if (isSelected) {
      flags |= ImGuiTreeNodeFlags_Selected;
    }

    if (!hasChildren) {
      flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    }

    const bool isOpen = ImGui::TreeNodeEx("Entity", flags, "%s", label.c_str());

    // ----------------------------------------------------
    // SELECTION
    // ----------------------------------------------------

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
      SelectEntity(context, entity);
    }

    // ----------------------------------------------------
    // ENTITY CONTEXT MENU
    // ----------------------------------------------------

    bool entityDestroyed = false;

    if (ImGui::BeginPopupContextItem("EntityContextMenu")) {

      SelectEntity(context, entity);

      ImGui::TextUnformatted(entityName.c_str());
      ImGui::Separator();

      if (ImGui::BeginMenu("Create Child")) {
        DrawCreateMenu(context, entity);
        ImGui::EndMenu();
      }

      ImGui::Separator();

      if (ImGui::MenuItem(ICON_FA_TRASH "  Delete")) {

        try {
          context.scene->DestroyEntity(entity);

          if (context.selectedEntity == entity) {
            context.selectedEntity = {};
          }

          entityDestroyed = true;

        } catch (const std::exception &exception) {

          std::cerr << "[HierarchyPanel] Failed to delete entity: "
                    << exception.what() << '\n';
        }
      }

      ImGui::EndPopup();
    }

    if (entityDestroyed) {

      // TreeNodeEx() returned true, so its tree scope
      // must be closed before returning.
      if (hasChildren && isOpen) {
        ImGui::TreePop();
      }

      ImGui::PopID();
      return;
    }

    // ----------------------------------------------------
    // DRAG SOURCE
    // ----------------------------------------------------

    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {

      ImGui::SetDragDropPayload(EntityDragPayload, &entityID, sizeof(entityID));

      ImGui::Text("%s", entityName.c_str());

      ImGui::EndDragDropSource();
    }

    // ----------------------------------------------------
    // DRAG TARGET
    // ----------------------------------------------------

    if (ImGui::BeginDragDropTarget()) {

      if (const ImGuiPayload *payload =
              ImGui::AcceptDragDropPayload(EntityDragPayload)) {

        if (payload->DataSize == sizeof(std::uint64_t)) {

          std::uint64_t draggedID = 0;

          std::memcpy(&draggedID, payload->Data, sizeof(draggedID));

          Entity draggedEntity = FindEntityByID(*context.scene, draggedID);

          if (draggedEntity.IsValid() && draggedEntity != entity) {

            if (!context.scene->SetParent(draggedEntity, entity, true)) {

              std::cerr << "[HierarchyPanel] Failed to reparent "
                        << "entity " << draggedID << " to entity " << entityID
                        << ".\n";
            }
          }
        }
      }

      ImGui::EndDragDropTarget();
    }

    // ----------------------------------------------------
    // RECURSIVE CHILD RENDERING
    // ----------------------------------------------------

    if (hasChildren && isOpen) {

      for (const Entity &child : children) {
        drawEntity(child);
      }

      ImGui::TreePop();
    }

    ImGui::PopID();
  };

  // --------------------------------------------------------
  // ROOT ENTITIES
  // --------------------------------------------------------

  const std::vector<Entity> entities = context.scene->GetEntities();

  for (const Entity &entity : entities) {

    if (!entity.IsValid()) {
      continue;
    }

    const Entity parent = context.scene->GetParent(entity);

    if (!parent.IsValid()) {
      drawEntity(entity);
    }
  }
}

} // namespace

// ============================================================
// HIERARCHY PANEL
// ============================================================

void HierarchyPanel::OnImGuiRender(EditorContext &context) {

  ImGui::TextUnformatted(ICON_FA_LAYER_GROUP "  Scene Objects");

  // --------------------------------------------------------
  // ADD BUTTON
  // --------------------------------------------------------

  ImGui::SameLine();

  if (ImGui::Button(ICON_FA_PLUS " Add")) {
    ImGui::OpenPopup("AddObjectPopup");
  }

  if (ImGui::BeginPopup("AddObjectPopup")) {
    DrawCreateMenu(context);
    ImGui::EndPopup();
  }

  ImGui::Separator();

  // --------------------------------------------------------
  // SCENE VALIDATION
  // --------------------------------------------------------

  if (context.scene == nullptr) {
    ImGui::TextDisabled("No scene loaded.");
    return;
  }

  // --------------------------------------------------------
  // ROOT ENTITY TREE
  // --------------------------------------------------------

  DrawEntityTree(context);

  // --------------------------------------------------------
  // BACKGROUND CONTEXT MENU
  // --------------------------------------------------------

  if (ImGui::BeginPopupContextWindow("HierarchyBackgroundContextMenu",
                                     ImGuiPopupFlags_MouseButtonRight |
                                         ImGuiPopupFlags_NoOpenOverItems)) {

    ImGui::TextUnformatted("Create");
    ImGui::Separator();

    DrawCreateMenu(context);

    ImGui::EndPopup();
  }

  // --------------------------------------------------------
  // EMPTY SPACE DROP TARGET
  // --------------------------------------------------------

  // Create a real ImGui item covering the remaining panel area.
  // This gives empty space a valid drag-drop target.

  const float remainingHeight = ImGui::GetContentRegionAvail().y;

  if (remainingHeight > 0.0f) {

    ImGui::InvisibleButton("HierarchyEmptyDropTarget",
                           ImVec2(-1.0f, remainingHeight));

    if (ImGui::BeginDragDropTarget()) {

      if (const ImGuiPayload *payload =
              ImGui::AcceptDragDropPayload(EntityDragPayload)) {

        if (payload->DataSize == sizeof(std::uint64_t)) {

          std::uint64_t draggedID = 0;

          std::memcpy(&draggedID, payload->Data, sizeof(draggedID));

          Entity draggedEntity = FindEntityByID(*context.scene, draggedID);

          if (draggedEntity.IsValid()) {

            if (!context.scene->RemoveParent(draggedEntity, true)) {

              std::cerr << "[HierarchyPanel] Failed to detach "
                        << "entity " << draggedID << ".\n";
            }
          }
        }
      }

      ImGui::EndDragDropTarget();
    }
  }
}

} // namespace Aether
