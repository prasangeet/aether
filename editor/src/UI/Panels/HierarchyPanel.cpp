
#include <Aether/Scene/Components/IDComponent.hpp>
#include <Aether/Scene/Components/NameComponent.hpp>
#include <Aether/Scene/Entity.hpp>
#include <Aether/Scene/Scene.hpp>

#include <AetherEditor/UI/Panels/HierarchyPanel.hpp>

#include <IconsFontAwesome6.h>
#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

namespace Aether {

namespace {

constexpr const char *EntityDragPayload = "AETHER_HIERARCHY_ENTITY";

// ------------------------------------------------------------
// HELPERS
// ------------------------------------------------------------

void SelectEntity(EditorContext &context, Entity entity) {
  if (entity.IsValid()) {
    context.selectedEntity = entity;
  }
}

std::string ToLower(std::string value) {
  std::transform(
      value.begin(), value.end(), value.begin(),
      [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

Entity FindEntityByID(Scene &scene, std::uint64_t entityID) {
  if (entityID == 0) {
    return {};
  }

  for (const Entity &entity : scene.GetEntities()) {
    if (!entity.IsValid() || !entity.HasComponent<IDComponent>()) {
      continue;
    }

    if (entity.GetComponent<IDComponent>().id == entityID) {
      return entity;
    }
  }

  return {};
}

bool MatchesSearch(Entity entity, const std::string &query) {
  if (query.empty()) {
    return true;
  }

  if (!entity.IsValid() || !entity.HasComponent<NameComponent>()) {
    return false;
  }

  const std::string name = ToLower(entity.GetComponent<NameComponent>().name);

  return name.find(query) != std::string::npos;
}

bool HasMatchingDescendant(Scene &scene, Entity entity,
                           const std::string &query) {
  for (const Entity &child : scene.GetChildren(entity)) {
    if (MatchesSearch(child, query) ||
        HasMatchingDescendant(scene, child, query)) {
      return true;
    }
  }

  return false;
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

  if (parent.IsValid() && !context.scene->SetParent(entity, parent, true)) {
    std::cerr << "[HierarchyPanel] Failed to parent primitive.\n";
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

  if (parent.IsValid() && !context.scene->SetParent(entity, parent, true)) {
    std::cerr << "[HierarchyPanel] Failed to parent GameObject.\n";
  }

  SelectEntity(context, entity);
}

// ------------------------------------------------------------
// CREATE MENU
// ------------------------------------------------------------

void DrawCreateMenu(EditorContext &context, Entity parent = {}) {
  if (ImGui::MenuItem(ICON_FA_FOLDER_PLUS "  Empty GameObject")) {
    CreateEmptyEntity(context, parent);
  }

  if (ImGui::BeginMenu(ICON_FA_CUBE "  3D Object")) {
    if (ImGui::MenuItem("Cube")) {
      CreatePrimitive(context, PrimitiveType::Cube, "Cube", parent);
    }

    if (ImGui::MenuItem("Cylinder")) {
      CreatePrimitive(context, PrimitiveType::Cylinder, "Cylinder", parent);
    }

    ImGui::EndMenu();
  }
}

// ------------------------------------------------------------
// DRAG AND DROP
// ------------------------------------------------------------

void HandleEntityDrop(EditorContext &context, Entity target,
                      const ImVec2 &rowMin, const ImVec2 &rowMax) {
  const float rowHeight = rowMax.y - rowMin.y;

  const float topBoundary = rowMin.y + rowHeight * 0.25f;
  const float bottomBoundary = rowMin.y + rowHeight * 0.75f;

  if (!ImGui::BeginDragDropTarget()) {
    return;
  }

  if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(
          EntityDragPayload, ImGuiDragDropFlags_AcceptBeforeDelivery)) {

    if (payload->DataSize == sizeof(std::uint64_t)) {
      std::uint64_t draggedID = 0;
      std::memcpy(&draggedID, payload->Data, sizeof(draggedID));

      Entity draggedEntity = FindEntityByID(*context.scene, draggedID);

      if (draggedEntity.IsValid() && draggedEntity != target) {
        const float mouseY = ImGui::GetMousePos().y;

        if (mouseY < topBoundary) {
          ImDrawList *drawList = ImGui::GetWindowDrawList();

          drawList->AddLine(ImVec2(rowMin.x, rowMin.y),
                            ImVec2(rowMax.x, rowMin.y),
                            IM_COL32(60, 160, 255, 255), 2.0f);
        } else if (mouseY > bottomBoundary) {
          ImDrawList *drawList = ImGui::GetWindowDrawList();

          drawList->AddLine(ImVec2(rowMin.x, rowMax.y),
                            ImVec2(rowMax.x, rowMax.y),
                            IM_COL32(60, 160, 255, 255), 2.0f);
        } else {
          ImDrawList *drawList = ImGui::GetWindowDrawList();

          drawList->AddRect(rowMin, rowMax, IM_COL32(60, 160, 255, 255), 3.0f,
                            0, 1.5f);
        }

        // Only modify the hierarchy when the payload is delivered.
        if (payload->IsDelivery()) {
          bool success = false;

          if (mouseY < topBoundary) {
            success = context.scene->MoveEntityBefore(draggedEntity, target);
          } else if (mouseY > bottomBoundary) {
            success = context.scene->MoveEntityAfter(draggedEntity, target);
          } else {
            success = context.scene->SetParent(draggedEntity, target, true);
          }

          if (!success) {
            std::cerr << "[HierarchyPanel] Failed to reorder or reparent "
                      << "entity " << draggedID << ".\n";
          }
        }
      }
    }
  }

  ImGui::EndDragDropTarget();
}

void HandleRootDrop(EditorContext &context) {
  if (!ImGui::BeginDragDropTarget()) {
    return;
  }

  if (const ImGuiPayload *payload =
          ImGui::AcceptDragDropPayload(EntityDragPayload)) {

    if (payload->DataSize == sizeof(std::uint64_t)) {
      std::uint64_t draggedID = 0;

      std::memcpy(&draggedID, payload->Data, sizeof(draggedID));

      Entity draggedEntity = FindEntityByID(*context.scene, draggedID);

      if (draggedEntity.IsValid()) {
        if (!context.scene->RemoveParent(draggedEntity, true)) {
          std::cerr << "[HierarchyPanel] Failed to move entity " << draggedID
                    << " to root.\n";
        }
      }
    }
  }

  ImGui::EndDragDropTarget();
}

// ------------------------------------------------------------
// ENTITY TREE
// ------------------------------------------------------------

void DrawEntityTree(EditorContext &context, Entity entity,
                    const std::string &query) {
  if (!entity.IsValid() || !entity.HasComponent<NameComponent>() ||
      !entity.HasComponent<IDComponent>()) {
    return;
  }

  const std::string entityName = entity.GetComponent<NameComponent>().name;

  const std::uint64_t entityID = entity.GetComponent<IDComponent>().id;

  const std::vector<Entity> children = context.scene->GetChildren(entity);

  const bool hasChildren = !children.empty();
  const bool isSelected = context.selectedEntity == entity;

  // Search filtering retains ancestors of matching objects.
  if (!MatchesSearch(entity, query) &&
      !HasMatchingDescendant(*context.scene, entity, query)) {
    return;
  }

  ImGui::PushID(static_cast<int>(entityID));

  const std::string label = std::string(ICON_FA_CUBE "  ") + entityName;

  ImGuiTreeNodeFlags flags =
      ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow |
      ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_FramePadding;

  if (isSelected) {
    flags |= ImGuiTreeNodeFlags_Selected;
  }

  if (!hasChildren) {
    flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
  }

  if (!query.empty() && HasMatchingDescendant(*context.scene, entity, query)) {
    ImGui::SetNextItemOpen(true);
  }

  const bool isOpen = ImGui::TreeNodeEx("Entity", flags, "%s", label.c_str());

  const ImVec2 rowMin = ImGui::GetItemRectMin();
  const ImVec2 rowMax = ImGui::GetItemRectMax();

  if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
    SelectEntity(context, entity);
  }

  // Context menu.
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
        std::cerr << "[HierarchyPanel] Delete failed: " << exception.what()
                  << '\n';
      }
    }

    ImGui::EndPopup();
  }

  if (entityDestroyed) {
    if (hasChildren && isOpen) {
      ImGui::TreePop();
    }

    ImGui::PopID();
    return;
  }

  // Drag source.
  if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
    ImGui::SetDragDropPayload(EntityDragPayload, &entityID, sizeof(entityID));

    ImGui::Text("%s", entityName.c_str());
    ImGui::EndDragDropSource();
  }

  // Drop target: move under this entity.
  HandleEntityDrop(context, entity, rowMin, rowMax);

  // Children.
  if (hasChildren && isOpen) {
    for (const Entity &child : children) {
      DrawEntityTree(context, child, query);
    }

    ImGui::TreePop();
  }

  ImGui::PopID();
}

// ------------------------------------------------------------
// ROOT ENTITIES
// ------------------------------------------------------------

void DrawRootEntities(EditorContext &context, const std::string &query) {
  const std::vector<Entity> entities = context.scene->GetRootEntities();

  for (const Entity &entity : entities) {
    if (!entity.IsValid()) {
      continue;
    }

    DrawEntityTree(context, entity, query);
  }
}

} // namespace

// ------------------------------------------------------------
// HIERARCHY PANEL
// ------------------------------------------------------------

void HierarchyPanel::OnImGuiRender(EditorContext &context) {
  if (context.scene == nullptr) {
    ImGui::TextDisabled("No scene loaded.");
    return;
  }

  // Header.
  ImGui::AlignTextToFramePadding();

  ImGui::Text("%s  Scene Objects", ICON_FA_LAYER_GROUP);

  ImGui::SameLine();

  ImGui::TextDisabled("(%zu)", context.scene->GetEntityCount());

  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 30.0f);

  if (ImGui::Button(ICON_FA_PLUS, ImVec2(28.0f, 0.0f))) {
    ImGui::OpenPopup("AddObjectPopup");
  }

  if (ImGui::BeginPopup("AddObjectPopup")) {
    DrawCreateMenu(context);
    ImGui::EndPopup();
  }

  ImGui::Separator();

  // Search.
  static char searchBuffer[128] = {};

  ImGui::SetNextItemWidth(-1.0f);

  ImGui::InputTextWithHint("##HierarchySearch",
                           ICON_FA_MAGNIFYING_GLASS "  Search GameObjects...",
                           searchBuffer, sizeof(searchBuffer));

  const std::string query = ToLower(searchBuffer);

  ImGui::Spacing();

  // Tree.
  ImGui::BeginChild("HierarchyTree", ImVec2(0.0f, 0.0f), false);

  DrawRootEntities(context, query);

  // Empty-space context menu.
  if (ImGui::BeginPopupContextWindow("HierarchyBackgroundContextMenu",
                                     ImGuiPopupFlags_MouseButtonRight |
                                         ImGuiPopupFlags_NoOpenOverItems)) {
    ImGui::TextUnformatted("Create");
    ImGui::Separator();

    DrawCreateMenu(context);

    ImGui::EndPopup();
  }

  // Empty-space drop target: move object to root.
  const float remainingHeight = ImGui::GetContentRegionAvail().y;

  if (remainingHeight > 0.0f) {
    ImGui::InvisibleButton("HierarchyEmptyDropTarget",
                           ImVec2(-1.0f, remainingHeight));

    HandleRootDrop(context);
  }

  ImGui::EndChild();
}

} // namespace Aether
