#include "EditorWidgets.h"

#include "EditorDragDrop.h"
#include "EditorTheme.h"
#include "Math/Math.h"

#include "imgui_internal.h"
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstring>
#include <format>
#include <numbers>
#include <ranges>
#include <span>

namespace EditorWidgets {

namespace {

// Point of a [-1, 1] icon-space coordinate inside the icon square.
ImVec2 P(const ImVec2 center, const float half, const float x, const float y) {
    return ImVec2{center.x + x * half, center.y + y * half};
}

void DrawArrowHead(ImDrawList* const drawList, const ImVec2 tip, const ImVec2 direction, const float size, const ImU32 color) {
    const ImVec2 normal{-direction.y, direction.x};
    const ImVec2 base{tip.x - direction.x * size, tip.y - direction.y * size};
    drawList->AddTriangleFilled(tip,
                                ImVec2{base.x + normal.x * size * 0.6f, base.y + normal.y * size * 0.6f},
                                ImVec2{base.x - normal.x * size * 0.6f, base.y - normal.y * size * 0.6f},
                                color);
}

void DrawPage(ImDrawList* const drawList, const ImVec2 c, const float h, const ImU32 color, const float thickness) {
    const std::array points{P(c, h, -0.62f, -0.85f), P(c, h, 0.25f, -0.85f), P(c, h, 0.62f, -0.48f),
                            P(c, h, 0.62f, 0.85f), P(c, h, -0.62f, 0.85f)};
    drawList->AddPolyline(points.data(), static_cast<int>(points.size()), color, thickness, ImDrawFlags_Closed);
    drawList->AddLine(P(c, h, 0.25f, -0.85f), P(c, h, 0.25f, -0.48f), color, thickness);
    drawList->AddLine(P(c, h, 0.25f, -0.48f), P(c, h, 0.62f, -0.48f), color, thickness);
}

void DrawCube(ImDrawList* const drawList, const ImVec2 c, const float h, const ImU32 color, const float thickness) {
    // Isometric cube: outer hexagon and the three edges meeting at the front corner.
    const ImVec2 top{P(c, h, 0.f, -0.85f)};
    const ImVec2 topRight{P(c, h, 0.75f, -0.42f)};
    const ImVec2 bottomRight{P(c, h, 0.75f, 0.42f)};
    const ImVec2 bottom{P(c, h, 0.f, 0.85f)};
    const ImVec2 bottomLeft{P(c, h, -0.75f, 0.42f)};
    const ImVec2 topLeft{P(c, h, -0.75f, -0.42f)};
    const ImVec2 middle{P(c, h, 0.f, 0.f)};
    const std::array hexagon{top, topRight, bottomRight, bottom, bottomLeft, topLeft};
    drawList->AddPolyline(hexagon.data(), static_cast<int>(hexagon.size()), color, thickness, ImDrawFlags_Closed);
    drawList->AddLine(topLeft, middle, color, thickness);
    drawList->AddLine(topRight, middle, color, thickness);
    drawList->AddLine(middle, bottom, color, thickness);
}

// Starts a property row: label in the first column, then moves to the value column with a full-width next item.
void BeginPropertyRow(const char* const label) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(EditorTheme::Colors::TextMuted, "%s", label);
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

float AxisButtonWidth() {
    return ImGui::GetFrameHeight() * 0.85f;
}

ImVec4 AxisColor(const char axis) {
    switch (axis) {
        case 'X': return EditorTheme::Colors::AxisX;
        case 'Y': return EditorTheme::Colors::AxisY;
        case 'Z': return EditorTheme::Colors::AxisZ;
        default: return EditorTheme::Colors::TextMuted;
    }
}

// The letter of an axis on its color, in front of the field of that coordinate. True when it was clicked.
bool AxisButton(const char* const axisLabel, const ImVec4 axisColor, const double resetValue) {
    ImGui::PushStyleColor(ImGuiCol_Button, axisColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{axisColor.x * 1.15f, axisColor.y * 1.15f, axisColor.z * 1.15f, 1.f});
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, axisColor);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.f);
    const bool clicked{ImGui::Button(axisLabel, ImVec2{AxisButtonWidth(), 0.f})};
    ImGui::SetItemTooltip("Reset to %g", resetValue);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    ImGui::SameLine(0.f, 0.f);
    return clicked;
}

bool AxisDrag(const char* const id, const char* const axisLabel, const ImVec4 axisColor, float& value,
              const float resetValue, const float speed, const float min, const float max, const char* const format,
              const float width) {
    ImGui::PushID(id);
    // min = max = 0 means no limits, as in FloatProperty.
    const bool hasLimits{min != 0.f || max != 0.f};
    const float reset{hasLimits ? std::clamp(resetValue, min, max) : resetValue};
    bool changed{false};
    if (AxisButton(axisLabel, axisColor, static_cast<double>(reset))) {
        value = reset;
        changed = true;
    }
    ImGui::SetNextItemWidth(std::max(1.f, width - AxisButtonWidth()));
    changed |= ImGui::DragFloat("##value", &value, speed, min, max, format,
                                hasLimits ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None);
    ImGui::PopID();
    return changed;
}

bool UintAxisDrag(const char* const id, const char* const axisLabel, const ImVec4 axisColor, uint32_t& value,
                  const uint32_t min, const uint32_t max, const float width) {
    ImGui::PushID(id);
    bool changed{false};
    if (AxisButton(axisLabel, axisColor, static_cast<double>(min))) {
        value = min;
        changed = true;
    }
    ImGui::SetNextItemWidth(std::max(1.f, width - AxisButtonWidth()));
    changed |= ImGui::DragScalar("##value", ImGuiDataType_U32, &value, 0.1f, &min, &max, "%u", ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopID();
    return changed;
}

// The width of the field of each of count coordinates, side by side in the value column.
float AxisFieldWidth(const float count) {
    const float spacing{ImGui::GetStyle().ItemInnerSpacing.x};
    return (ImGui::GetContentRegionAvail().x - spacing * (count - 1.f)) / count;
}

// A row with a drag field for each coordinate, along the axis of its letter in axes.
bool FloatAxesProperty(const char* const label, const std::span<float> coordinates, const char* const axes, const float resetValue,
                       const float speed, const float min, const float max, const char* const format) {
    assert(std::strlen(axes) == coordinates.size());
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const float fieldWidth{AxisFieldWidth(static_cast<float>(coordinates.size()))};
    bool changed{false};
    for (auto&& [axis, coordinate] : std::views::enumerate(coordinates)) {
        if (axis > 0) {
            ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
        }
        const std::array letter{axes[axis], '\0'};
        changed |= AxisDrag(letter.data(), letter.data(), AxisColor(axes[axis]), coordinate, resetValue, speed, min, max, format, fieldWidth);
    }
    ImGui::PopID();
    return changed;
}

// A row with a drag field of a whole number for each coordinate, along the axis of its letter in axes.
bool UintAxesProperty(const char* const label, const std::span<uint32_t> coordinates, const char* const axes,
                      const uint32_t min, const uint32_t max) {
    assert(std::strlen(axes) == coordinates.size());
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const float fieldWidth{AxisFieldWidth(static_cast<float>(coordinates.size()))};
    bool changed{false};
    for (auto&& [axis, coordinate] : std::views::enumerate(coordinates)) {
        if (axis > 0) {
            ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
        }
        const std::array letter{axes[axis], '\0'};
        changed |= UintAxisDrag(letter.data(), letter.data(), AxisColor(axes[axis]), coordinate, min, max, fieldWidth);
    }
    ImGui::PopID();
    return changed;
}

bool IsSameRotation(const glm::quat a, const glm::quat b) {
    // q and -q are the same rotation. The dot product is the cosine of half the angle between the two, which near 1
    // changes with the square of the angle: with the default tolerance a turn of half a degree would be missed.
    constexpr float tolerance{1.e-6f};
    return Math::IsNearlyEqual(std::abs(glm::dot(a, b)), 1.f, tolerance);
}

// Numbers that ImGui keeps for the widget that is being drawn, from frame to frame. Zeros at first.
template<glm::length_t Size>
void Recall(const std::span<float, Size> numbers, const int firstKey) {
    for (auto&& [i, number] : std::views::enumerate(numbers)) {
        number = ImGui::GetStateStorage()->GetFloat(ImGui::GetID(firstKey + static_cast<int>(i)));
    }
}

template<glm::length_t Size>
void Remember(const std::span<const float, Size> numbers, const int firstKey) {
    for (auto&& [i, number] : std::views::enumerate(numbers)) {
        ImGui::GetStateStorage()->SetFloat(ImGui::GetID(firstKey + static_cast<int>(i)), number);
    }
}

}

ImU32 ToU32(const ImVec4 color) {
    return ImGui::ColorConvertFloat4ToU32(color);
}

#pragma region Icons

// Lines and shapes: no font of icons is needed.
void DrawIcon(ImDrawList* const drawList, const Icon icon, const ImVec2 center, const float size, const ImU32 color) {
    const float h{size * 0.5f};
    const float t{std::max(1.f, size * 0.09f)};
    const ImVec2 c{center};

    switch (icon) {
        case Icon::Entity: {
            const std::array diamond{P(c, h, 0.f, -0.75f), P(c, h, 0.75f, 0.f), P(c, h, 0.f, 0.75f), P(c, h, -0.75f, 0.f)};
            drawList->AddPolyline(diamond.data(), static_cast<int>(diamond.size()), color, t, ImDrawFlags_Closed);
            break;
        }
        case Icon::Mesh:
        case Icon::Local:
            DrawCube(drawList, c, h, color, t);
            break;
        case Icon::PointLight: {
            // Light bulb: glass, then the screw base.
            drawList->AddCircleFilled(P(c, h, 0.f, -0.2f), h * 0.55f, color, 20);
            drawList->AddRectFilled(P(c, h, -0.28f, 0.38f), P(c, h, 0.28f, 0.55f), color, 1.f);
            drawList->AddRectFilled(P(c, h, -0.2f, 0.65f), P(c, h, 0.2f, 0.8f), color, 1.f);
            break;
        }
        case Icon::DirectionalLight: {
            drawList->AddCircleFilled(c, h * 0.32f, color, 20);
            for (int i{0}; i < 8; ++i) {
                const float angle{static_cast<float>(i) * std::numbers::pi_v<float> / 4.f};
                const ImVec2 direction{std::cos(angle), std::sin(angle)};
                drawList->AddLine(P(c, h, direction.x * 0.52f, direction.y * 0.52f),
                                  P(c, h, direction.x * 0.85f, direction.y * 0.85f), color, t);
            }
            break;
        }
        case Icon::Camera: {
            drawList->AddRectFilled(P(c, h, -0.85f, -0.45f), P(c, h, 0.3f, 0.45f), color, h * 0.15f);
            drawList->AddTriangleFilled(P(c, h, 0.35f, 0.f), P(c, h, 0.85f, -0.4f), P(c, h, 0.85f, 0.4f), color);
            break;
        }
        case Icon::Folder: {
            drawList->AddRectFilled(P(c, h, -0.85f, -0.62f), P(c, h, -0.1f, -0.3f), color, h * 0.12f);
            drawList->AddRectFilled(P(c, h, -0.85f, -0.4f), P(c, h, 0.85f, 0.7f), color, h * 0.12f);
            break;
        }
        case Icon::File:
            DrawPage(drawList, c, h, color, t);
            break;
        case Icon::Model: {
            DrawPage(drawList, c, h, color, t);
            DrawCube(drawList, P(c, h, 0.f, 0.18f), h * 0.42f, color, std::max(1.f, t * 0.8f));
            break;
        }
        case Icon::Image: {
            drawList->AddRect(P(c, h, -0.8f, -0.65f), P(c, h, 0.8f, 0.65f), color, h * 0.1f, t);
            drawList->AddTriangleFilled(P(c, h, -0.6f, 0.45f), P(c, h, -0.15f, -0.15f), P(c, h, 0.25f, 0.45f), color);
            drawList->AddTriangleFilled(P(c, h, 0.05f, 0.45f), P(c, h, 0.35f, 0.05f), P(c, h, 0.6f, 0.45f), color);
            drawList->AddCircleFilled(P(c, h, 0.4f, -0.3f), h * 0.13f, color);
            break;
        }
        case Icon::Play:
            drawList->AddTriangleFilled(P(c, h, -0.5f, -0.65f), P(c, h, 0.7f, 0.f), P(c, h, -0.5f, 0.65f), color);
            break;
        case Icon::Pause:
            drawList->AddRectFilled(P(c, h, -0.55f, -0.62f), P(c, h, -0.15f, 0.62f), color, 1.f);
            drawList->AddRectFilled(P(c, h, 0.15f, -0.62f), P(c, h, 0.55f, 0.62f), color, 1.f);
            break;
        case Icon::Step:
            drawList->AddTriangleFilled(P(c, h, -0.6f, -0.6f), P(c, h, 0.3f, 0.f), P(c, h, -0.6f, 0.6f), color);
            drawList->AddRectFilled(P(c, h, 0.35f, -0.6f), P(c, h, 0.65f, 0.6f), color, 1.f);
            break;
        case Icon::Stop:
            drawList->AddRectFilled(P(c, h, -0.55f, -0.55f), P(c, h, 0.55f, 0.55f), color, h * 0.12f);
            break;
        case Icon::Translate: {
            const float arrow{h * 0.32f};
            drawList->AddLine(P(c, h, -0.6f, 0.f), P(c, h, 0.6f, 0.f), color, t);
            drawList->AddLine(P(c, h, 0.f, -0.6f), P(c, h, 0.f, 0.6f), color, t);
            DrawArrowHead(drawList, P(c, h, 0.9f, 0.f), ImVec2{1.f, 0.f}, arrow, color);
            DrawArrowHead(drawList, P(c, h, -0.9f, 0.f), ImVec2{-1.f, 0.f}, arrow, color);
            DrawArrowHead(drawList, P(c, h, 0.f, -0.9f), ImVec2{0.f, -1.f}, arrow, color);
            DrawArrowHead(drawList, P(c, h, 0.f, 0.9f), ImVec2{0.f, 1.f}, arrow, color);
            break;
        }
        case Icon::Rotate: {
            // Three quarters of a circle, with an arrow head continuing the arc at its end.
            constexpr float pi{std::numbers::pi_v<float>};
            const float radius{h * 0.6f};
            constexpr float startAngle{pi * 0.5f};
            constexpr float endAngle{pi * 1.85f};
            drawList->PathArcTo(c, radius, startAngle, endAngle, 24);
            drawList->PathStroke(color, t);
            const ImVec2 end{c.x + std::cos(endAngle) * radius, c.y + std::sin(endAngle) * radius};
            const ImVec2 tangent{-std::sin(endAngle), std::cos(endAngle)};
            const float arrowSize{h * 0.42f};
            DrawArrowHead(drawList, ImVec2{end.x + tangent.x * arrowSize * 0.6f, end.y + tangent.y * arrowSize * 0.6f},
                          tangent, arrowSize, color);
            break;
        }
        case Icon::Scale: {
            drawList->AddRect(P(c, h, -0.8f, -0.1f), P(c, h, 0.1f, 0.8f), color, 1.f, t);
            drawList->AddLine(P(c, h, -0.1f, 0.1f), P(c, h, 0.65f, -0.65f), color, t);
            DrawArrowHead(drawList, P(c, h, 0.85f, -0.85f), ImVec2{0.707f, -0.707f}, h * 0.36f, color);
            break;
        }
        case Icon::World: {
            drawList->AddCircle(c, h * 0.8f, color, 24, t);
            drawList->AddLine(P(c, h, -0.8f, 0.f), P(c, h, 0.8f, 0.f), color, t);
            drawList->AddEllipse(c, ImVec2{h * 0.35f, h * 0.8f}, color, 0.f, 24, t);
            break;
        }
        case Icon::Search: {
            drawList->AddCircle(P(c, h, -0.15f, -0.15f), h * 0.5f, color, 20, t);
            drawList->AddLine(P(c, h, 0.22f, 0.22f), P(c, h, 0.75f, 0.75f), color, t * 1.4f);
            break;
        }
        case Icon::Info:
        case Icon::Error: {
            drawList->AddCircleFilled(c, h * 0.8f, color, 24);
            const ImU32 inner{ToU32(EditorTheme::Colors::Background)};
            if (icon == Icon::Info) {
                drawList->AddRectFilled(P(c, h, -0.1f, -0.15f), P(c, h, 0.1f, 0.5f), inner);
                drawList->AddCircleFilled(P(c, h, 0.f, -0.42f), h * 0.11f, inner);
            } else {
                drawList->AddLine(P(c, h, -0.35f, -0.35f), P(c, h, 0.35f, 0.35f), inner, t * 1.3f);
                drawList->AddLine(P(c, h, 0.35f, -0.35f), P(c, h, -0.35f, 0.35f), inner, t * 1.3f);
            }
            break;
        }
        case Icon::Warning: {
            drawList->AddTriangleFilled(P(c, h, 0.f, -0.85f), P(c, h, 0.9f, 0.75f), P(c, h, -0.9f, 0.75f), color);
            const ImU32 inner{ToU32(EditorTheme::Colors::Background)};
            drawList->AddRectFilled(P(c, h, -0.09f, -0.35f), P(c, h, 0.09f, 0.25f), inner);
            drawList->AddCircleFilled(P(c, h, 0.f, 0.48f), h * 0.1f, inner);
            break;
        }
        case Icon::Plus:
            drawList->AddLine(P(c, h, -0.6f, 0.f), P(c, h, 0.6f, 0.f), color, t * 1.3f);
            drawList->AddLine(P(c, h, 0.f, -0.6f), P(c, h, 0.f, 0.6f), color, t * 1.3f);
            break;
        case Icon::More:
            for (int i{-1}; i <= 1; ++i) {
                drawList->AddCircleFilled(P(c, h, 0.f, static_cast<float>(i) * 0.5f), h * 0.13f, color);
            }
            break;
        case Icon::ChevronRight: {
            const std::array points{P(c, h, -0.2f, -0.5f), P(c, h, 0.3f, 0.f), P(c, h, -0.2f, 0.5f)};
            drawList->AddPolyline(points.data(), static_cast<int>(points.size()), color, t);
            break;
        }
    }
}

void InlineIcon(const Icon icon, const ImVec4 color) {
    const float size{ImGui::GetTextLineHeight()};
    const ImVec2 position{ImGui::GetCursorScreenPos()};
    ImGui::Dummy(ImVec2{size, size});
    DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2{position.x + size * 0.5f, position.y + size * 0.5f}, size * 0.9f,
             ToU32(color));
}

bool IconButton(const char* const id, const Icon icon, const char* const tooltip, const bool selected) {
    const float size{ImGui::GetFrameHeight()};
    const ImVec2 position{ImGui::GetCursorScreenPos()};
    const bool isDisabled{(ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0};

    const bool pressed{ImGui::InvisibleButton(id, ImVec2{size, size})};
    const bool hovered{ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)};
    const bool held{ImGui::IsItemActive()};

    auto* const drawList{ImGui::GetWindowDrawList()};
    const ImVec2 maximum{position.x + size, position.y + size};
    const float rounding{ImGui::GetStyle().FrameRounding};
    if (selected) {
        const auto& accent{EditorTheme::Colors::Accent};
        drawList->AddRectFilled(position, maximum, ToU32(ImVec4{accent.x, accent.y, accent.z, held ? 0.55f : 0.35f}), rounding);
    } else if (hovered && !isDisabled) {
        drawList->AddRectFilled(position, maximum, ImGui::GetColorU32(held ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered), rounding);
    }

    ImVec4 color{selected ? EditorTheme::Colors::Text : ImGui::GetStyleColorVec4(ImGuiCol_Text)};
    if (isDisabled) {
        color = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    }
    DrawIcon(drawList, icon, ImVec2{position.x + size * 0.5f, position.y + size * 0.5f}, size * 0.52f, ToU32(color));

    if (tooltip && hovered) {
        ImGui::SetTooltip("%s", tooltip);
    }
    return pressed && !isDisabled;
}

#pragma endregion

#pragma region Properties

bool BeginPropertyTable(const char* const id) {
    constexpr ImGuiTableFlags flags{ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_PadOuterX};
    if (!ImGui::BeginTable(id, 2, flags)) {
        return false;
    }
    const float labelWidth{std::max(ImGui::GetFontSize() * 6.f, ImGui::GetContentRegionAvail().x * 0.32f)};
    ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, labelWidth);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
    return true;
}

void EndPropertyTable() {
    ImGui::EndTable();
}

bool FloatProperty(const char* const label, float& value, const float speed, const float min, const float max,
                   const char* const format) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    // min = max = 0 means no limits (AlwaysClamp would clamp every edit to 0).
    const bool hasLimits{min != 0.f || max != 0.f};
    const bool changed{ImGui::DragFloat("##value", &value, speed, min, max, format,
                                        hasLimits ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None)};
    ImGui::PopID();
    return changed;
}

bool UintProperty(const char* const label, uint32_t& value, const uint32_t min, const uint32_t max) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::DragScalar("##value", ImGuiDataType_U32, &value, 0.1f, &min, &max, "%u", ImGuiSliderFlags_AlwaysClamp)};
    ImGui::PopID();
    return changed;
}

bool IntProperty(const char* const label, int32_t& value, const int32_t min, const int32_t max) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::DragScalar("##value", ImGuiDataType_S32, &value, 0.1f, &min, &max, "%d", ImGuiSliderFlags_AlwaysClamp)};
    ImGui::PopID();
    return changed;
}

bool BoolProperty(const char* const label, bool& value) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::Checkbox("##value", &value)};
    ImGui::PopID();
    return changed;
}

bool ChoiceProperty(const char* const label, int& choice, const std::span<const char* const> names) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::Combo("##value", &choice, names.data(), static_cast<int>(names.size()))};
    ImGui::PopID();
    return changed;
}

bool Vec3Property(const char* const label, glm::vec3& value, const float resetValue, const float speed,
                  const float min, const float max, const char* const format) {
    return FloatAxesProperty(label, std::span{glm::value_ptr(value), 3}, "XYZ", resetValue, speed, min, max, format);
}

bool Vec2Property(const char* const label, glm::vec2& value, const char* const axes, const float resetValue,
                  const float speed, const float min, const float max, const char* const format) {
    return FloatAxesProperty(label, std::span{glm::value_ptr(value), 2}, axes, resetValue, speed, min, max, format);
}

bool Vec4Property(const char* const label, glm::vec4& value, const float speed, const float min, const float max, const char* const format) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    // min = max = 0 means no limits, as in FloatProperty.
    const bool hasLimits{min != 0.f || max != 0.f};
    const bool changed{ImGui::DragFloat4("##value", &value.x, speed, min, max, format, hasLimits ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None)};
    ImGui::PopID();
    return changed;
}

bool RotationProperty(const char* const label, glm::quat& rotation) {
    // Finding the degrees again in every frame makes them jump while they are dragged, because several describe the same rotation:
    // the ones that were shown stay as long as the rotation is the one they gave.
    constexpr int degreesKey{0};
    constexpr int rotationKey{3};
    glm::vec3 degrees{};
    glm::vec4 shown{};
    ImGui::PushID(label);
    Recall<3>(std::span<float, 3>{glm::value_ptr(degrees), 3}, degreesKey);
    Recall<4>(std::span<float, 4>{glm::value_ptr(shown), 4}, rotationKey);
    ImGui::PopID();
    if (!IsSameRotation(glm::quat::wxyz(shown.w, shown.x, shown.y, shown.z), rotation)) {
        degrees = glm::degrees(glm::eulerAngles(rotation));
    }
    const bool changed{Vec3Property(label, degrees, 0.f, 0.5f, 0.f, 0.f, "%.1f\u00B0")};
    if (changed) {
        rotation = glm::normalize(glm::quat{glm::radians(degrees)});
    }
    shown = glm::vec4{rotation.x, rotation.y, rotation.z, rotation.w};
    ImGui::PushID(label);
    Remember<3>(std::span<const float, 3>{glm::value_ptr(degrees), 3}, degreesKey);
    Remember<4>(std::span<const float, 4>{glm::value_ptr(shown), 4}, rotationKey);
    ImGui::PopID();
    return changed;
}

bool Uvec2Property(const char* const label, glm::uvec2& value, const uint32_t min, const uint32_t max, const char* const axes) {
    return UintAxesProperty(label, std::span{glm::value_ptr(value), 2}, axes, min, max);
}

bool Uvec3Property(const char* const label, glm::uvec3& value, const uint32_t min, const uint32_t max) {
    return UintAxesProperty(label, std::span{glm::value_ptr(value), 3}, "XYZ", min, max);
}

bool ColorProperty(const char* const label, glm::vec3& color) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::ColorEdit3("##value", &color.x, ImGuiColorEditFlags_Float)};
    ImGui::PopID();
    return changed;
}

bool ColorProperty(const char* const label, glm::vec4& color) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool changed{ImGui::ColorEdit4("##value", &color.x, ImGuiColorEditFlags_Float)};
    ImGui::PopID();
    return changed;
}

bool TextProperty(const char* const label, std::string& text) {
    ImGui::PushID(label);
    BeginPropertyRow(label);

    std::array<char, 256> buffer{};
    const auto length{std::min(text.size(), buffer.size() - 1)};
    std::memcpy(buffer.data(), text.data(), length);

    // Applied on Enter or when the field loses focus, so the text is not rewritten on every keystroke.
    bool changed{false};
    if (ImGui::InputText("##value", buffer.data(), buffer.size(), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll) ||
        ImGui::IsItemDeactivatedAfterEdit()) {
        if (text != buffer.data()) {
            text = buffer.data();
            changed = true;
        }
    }
    ImGui::PopID();
    return changed;
}

bool EntityProperty(const char* const label, entt::entity& entity, const char* const name) {
    ImGui::PushID(label);
    BeginPropertyRow(label);
    const bool isNone{entity == entt::null};
    const float clearWidth{isNone ? 0.f : ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x};
    // The label of the button is what it shows: its identifier is what follows.
    ImGui::Button(std::format("{}##value", name).c_str(), ImVec2{ImGui::GetContentRegionAvail().x - clearWidth, 0.f});
    ImGui::SetItemTooltip("Drop an entity here, from the Hierarchy");
    const auto dropped{EditorDragDrop::AcceptEntity()};
    if (dropped) {
        entity = *dropped;
    }
    bool isCleared{false};
    if (!isNone) {
        ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
        isCleared = ImGui::Button("x##clear", ImVec2{ImGui::GetFrameHeight(), 0.f});
        ImGui::SetItemTooltip("None");
    }
    if (isCleared) {
        entity = entt::null;
    }
    ImGui::PopID();
    return dropped || isCleared;
}

void BeginPropertyGroup(const char* const label) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::PushID(label);
    ImGui::Indent();
}

void EndPropertyGroup() {
    // In the column of the names, which is the one that was indented.
    ImGui::TableSetColumnIndex(0);
    ImGui::Unindent();
    ImGui::PopID();
}

void ReadOnlyProperty(const char* const label, const char* const value) {
    BeginPropertyRow(label);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(value);
}

#pragma endregion

bool BeginComponent(const char* const label, const Icon icon, const ImVec4 iconColor, bool* const removeRequested) {
    constexpr ImGuiTreeNodeFlags flags{ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
                                       ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap |
                                       ImGuiTreeNodeFlags_FramePadding};

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, ImGui::GetStyle().FramePadding.y + 1.f});
    ImGui::PushStyleColor(ImGuiCol_Header, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgActive));

    const ImVec2 headerPosition{ImGui::GetCursorScreenPos()};
    const float rightEdge{ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x};
    const float headerHeight{ImGui::GetFrameHeight()};
    // The label is the node ID (the tree node stays on the ID stack until EndComponent()).
    // Leading spaces leave room for the icon, drawn after the arrow.
    const bool isOpen{ImGui::TreeNodeEx(label, flags, "      %s", label)};

    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();

    const float iconSize{ImGui::GetTextLineHeight() * 0.85f};
    const float iconX{headerPosition.x + ImGui::GetStyle().FramePadding.x + ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.x + iconSize * 0.5f};
    DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2{iconX, headerPosition.y + headerHeight * 0.5f}, iconSize, ToU32(iconColor));

    if (removeRequested) {
        *removeRequested = false;
        ImGui::PushID(label);
        ImGui::SameLine(rightEdge - headerHeight);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{0.f, 0.f});
        if (IconButton("##options", Icon::More, nullptr)) {
            ImGui::OpenPopup("ComponentOptions");
        }
        ImGui::PopStyleVar();
        if (ImGui::BeginPopup("ComponentOptions")) {
            if (ImGui::MenuItem("Remove component")) {
                *removeRequested = true;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }

    if (isOpen) {
        ImGui::Spacing();
    }
    return isOpen;
}

void EndComponent() {
    ImGui::Spacing();
    ImGui::TreePop();
}

#pragma region Other widgets

bool SearchField(const char* const id, const std::span<char> buffer, const char* const hint, const float width) {
    ImGui::PushID(id);
    const float iconAreaWidth{ImGui::GetFrameHeight()};
    const ImVec2 position{ImGui::GetCursorScreenPos()};
    const bool hasText{buffer[0] != '\0'};
    const float clearButtonWidth{hasText ? ImGui::GetFrameHeight() : 0.f};

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{iconAreaWidth, ImGui::GetStyle().FramePadding.y});
    const float totalWidth{width > 0.f ? width : ImGui::GetContentRegionAvail().x};
    ImGui::SetNextItemWidth(std::max(1.f, totalWidth - clearButtonWidth - (hasText ? ImGui::GetStyle().ItemInnerSpacing.x : 0.f)));
    bool changed{ImGui::InputTextWithHint("##search", hint, buffer.data(), buffer.size())};
    ImGui::PopStyleVar();

    const float height{ImGui::GetFrameHeight()};
    DrawIcon(ImGui::GetWindowDrawList(), Icon::Search, ImVec2{position.x + iconAreaWidth * 0.55f, position.y + height * 0.5f},
             height * 0.45f, ImGui::GetColorU32(ImGuiCol_TextDisabled));

    if (hasText) {
        ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
        if (ImGui::Button("x", ImVec2{clearButtonWidth, 0.f})) {
            buffer[0] = '\0';
            changed = true;
        }
        ImGui::SetItemTooltip("Clear search");
    }
    ImGui::PopID();
    return changed;
}

void EmptyState(const char* const text) {
    const ImVec2 available{ImGui::GetContentRegionAvail()};
    const float wrapWidth{std::max(available.x * 0.8f, 1.f)};
    const ImVec2 textSize{ImGui::CalcTextSize(text, nullptr, false, wrapWidth)};
    const ImVec2 cursor{ImGui::GetCursorPos()};
    ImGui::SetCursorPos(ImVec2{cursor.x + std::max(0.f, (available.x - textSize.x) * 0.5f),
                               cursor.y + std::max(0.f, (available.y - textSize.y) * 0.4f)});
    ImGui::PushStyleColor(ImGuiCol_Text, EditorTheme::Colors::TextMuted);
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + wrapWidth);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

#pragma endregion

bool ContainsIgnoreCase(const std::string_view haystack, const std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    return std::ranges::contains_subrange(haystack, needle, [](const char a, const char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}

}
