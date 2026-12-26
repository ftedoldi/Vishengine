// Every system declares what it accesses in a comment of its header:
//
//     // reads: A, B (notes)
//     // writes: C, D
//
// The order of the pipeline relies on it, so it is checked against the code: what the code accesses must be declared, and what is
// declared must be accessed. A type that is both read and written can be listed only among the written ones.
// Notes have no nested parentheses. Destroyed entities are not checked: say it in the description of the system.

#include "Support/SourceFiles.h"

#include <gmock/gmock.h>

#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

using Names = std::set<std::string>;

struct Access {
    Names Reads{};
    Names Writes{};
};

// The functions that receive the registry, or the render context, and access it on behalf of the system.
const std::map<std::string, Access>& KnownHelpers() {
    static const std::map<std::string, Access> helpers{
        {"TransformUtils::SetRelativeTransform", {{}, {"RelativeTransform", "TransformDirtyFlag"}}},
        {"TransformUtils::SetRelativeTransforms", {{}, {"RelativeTransform", "TransformDirtyFlag"}}},
        {"TransformUtils::ComputeWorldTransform", {{"RelativeTransform", "Relationship"}, {}}},
        {"MeshNodeFactory::AddMeshes",
         {{}, {"MeshNode", "MeshOwner", "Mesh", "Material", "WorldTransform", "BoundingBox", "RelativeTransform", "TransformDirtyFlag", "Relationship"}}},
        {"MeshNodeFactory::RemoveMeshes", {{}, {"MeshNode"}}},
        {"EditorSelection::Select", {{}, {"SelectedTag"}}},
        {"EditorSelection::Clear", {{}, {"SelectedTag"}}},
        {"EntityUtils::DestroyHierarchy", {{"MeshNode"}, {"Relationship"}}},
        {"RenderPasses::ForEach", {{"View", "ViewTransform", "Projection"}, {}}},
        {"RenderPasses::GetCullingFrustum", {{"View", "ViewTransform", "Projection"}, {}}},
        {"VE::DebugPasses::GetShownCullingFrustum", {{"DebugView", "ViewTransform", "Projection"}, {}}},
        {"VE::DebugPasses::FindShownView", {{"DebugView", "View", "ViewTransform", "Projection"}, {}}},
        {"RenderPasses::CullAndBind", {{"View", "ViewTransform", "Projection", "GpuScene"}, {}}},
        {"RenderPasses::DrawVisibleDepths", {{"View", "ViewTransform", "Projection", "GpuScene", "CullingSettings"}, {}}},
        {"RenderPasses::IsViewpoint", {{"ViewTransform", "Projection"}, {}}},
        {"Set",
         {{"PointLight", "LightCone", "DirectionalLight", "WorldTransform", "ShadowCascade", "View", "ViewTransform", "Projection", "Framebuffer", "SkySettings", "FogSettings"},
          {}}},
        {"VE::Scene::FindSun", {{"ShadowCascade", "DirectionalLight", "WorldTransform"}, {}}},
        {"Gather",
         {{"PlaneCollider", "SphereCollider", "BoxCollider", "CapsuleCollider", "MeshCollider", "MeshNode", "Mesh", "RelativeTransform", "Relationship"}, {}}},
        {"VE::SolverUtils::ForEachNewObject", {{"Rope", "Cloth", "LooseParticles", "RelativeTransform", "Relationship"}, {}}},
        {"VE::SolverUtils::PrepareStep", {{"RelativeTransform", "Relationship"}, {}}},
        {"octree->Raycast", {{"Octree"}, {}}},
        {"octree->Update", {{"BoundingBox", "WorldTransform"}, {"Octree", "OctreeLocation"}}},
        {"octree->Insert", {{"BoundingBox", "WorldTransform"}, {"Octree", "OctreeLocation"}}},
        {"Init", {{"BoundingBox", "WorldTransform"}, {"Octree", "OctreeLocation"}}},
    };
    return helpers;
}

// The last part of a qualified name.
std::string WithoutNamespace(const std::string& name) {
    const auto position{name.rfind("::")};
    return position == std::string::npos ? name : name.substr(position + 2);
}

// Calls use(type, is const) for each type of a template argument list.
template<typename Use>
void ForEachType(const std::string& arguments, const Use& use) {
    const std::regex type{R"((const\s+)?([A-Za-z_][\w:]*))"};
    for (std::sregex_iterator it{arguments.begin(), arguments.end(), type}; it != std::sregex_iterator{}; ++it) {
        use(WithoutNamespace((*it)[2].str()), (*it)[1].matched);
    }
}

// What the code of a system accesses. The calls that cannot be understood are added to unknownCalls.
Access FindAccesses(std::string code, Names& unknownCalls) {
    code = std::regex_replace(code, std::regex{R"(//[^\n]*)"}, "");
    Access access{};

    const std::regex call{R"(\b(view|get|try_get|find|all_of|any_of|exclude|emplace|emplace_or_replace|get_or_emplace|replace|patch|remove|erase|clear)<([^<>]*)>)"};
    for (std::sregex_iterator it{code.begin(), code.end(), call}; it != std::sregex_iterator{}; ++it) {
        const auto function{(*it)[1].str()};
        const bool onlyChecks{function == "all_of" || function == "any_of" || function == "exclude"};
        const bool dependsOnConst{function == "view" || function == "get" || function == "try_get" || function == "find"};
        ForEachType((*it)[2].str(), [&](const std::string& type, const bool isConst) {
            (onlyChecks || (dependsOnConst && isConst) ? access.Reads : access.Writes).insert(type);
        });
    }

    // Storages: written unless they are bound to a const reference. The named ones go by their name.
    const std::regex storage{R"((const\s+auto&|auto&)\s+\w+\{registry\.storage<([\w:]+)>\((\w*)\)\})"};
    for (std::sregex_iterator it{code.begin(), code.end(), storage}; it != std::sregex_iterator{}; ++it) {
        const auto name{(*it)[3].length() > 0 ? (*it)[3].str() : WithoutNamespace((*it)[2].str())};
        ((*it)[1].str().starts_with("const") ? access.Reads : access.Writes).insert(name);
    }

    // The resources of the render context.
    if (code.contains("context.Scene")) {
        access.Reads.insert("GpuScene");
    }
    // The picker takes the whole context: it reads its scene.
    if (code.contains("_meshPicker.Pick(context")) {
        access.Reads.insert("GpuScene");
    }
    // Whoever only passes them on is a helper's business. Output: of the target that RenderPasses::ForEach() gives.
    if (code.contains("context.Framebuffers.") || code.contains("drawn.Output.")) {
        access.Writes.insert("Framebuffer");
    }
    if (code.contains("context.Targets.Find(")) {
        access.Reads.insert("SceneTarget");
    }
    if (code.contains("context.Sky.")) {
        (code.contains("context.Sky.Update(") ? access.Writes : access.Reads).insert("Sky");
    }
    if (code.contains("context.Targets.Prepare(")) {
        access.Writes.insert("SceneTarget");
    }

    // The registry passed to somebody else.
    const std::regex argument{R"([(,]\s*registry\s*[,)])"};
    for (std::sregex_iterator it{code.begin(), code.end(), argument}; it != std::sregex_iterator{}; ++it) {
        // Back to the parenthesis of the call, and to the name before it.
        auto position{static_cast<std::size_t>(it->position())};
        for (int depth{code[position] == '(' ? 0 : 1}; depth > 0;) {
            --position;
            depth += code[position] == ')' ? 1 : code[position] == '(' ? -1 : 0;
        }
        auto begin{position};
        while (begin > 0 && (std::isalnum(static_cast<unsigned char>(code[begin - 1])) || std::string_view{"_:>-"}.contains(code[begin - 1]))) {
            --begin;
        }
        const auto callee{code.substr(begin, position - begin)};
        if (const auto helper{KnownHelpers().find(callee)}; helper != KnownHelpers().end()) {
            access.Reads.insert(helper->second.Reads.begin(), helper->second.Reads.end());
            access.Writes.insert(helper->second.Writes.begin(), helper->second.Writes.end());
        } else if (!std::regex_search(code, std::regex{"\\b" + callee + R"(\([^)]*entt::registry)"})) {
            // Not defined in this file either.
            unknownCalls.insert(callee);
        }
    }
    return access;
}

// The contract declared in a header.
Access FindContract(const std::string& header) {
    Access contract{};
    const std::regex declaration{R"(// (reads|writes):([^\n]*(\n//  [^\n]*)*))"};
    for (std::sregex_iterator it{header.begin(), header.end(), declaration}; it != std::sregex_iterator{}; ++it) {
        auto& names{(*it)[1].str() == "reads" ? contract.Reads : contract.Writes};
        const auto list{std::regex_replace((*it)[2].str(), std::regex{R"(\([^)]*\)|//)"}, "")};
        const std::regex name{R"(\w+)"};
        for (std::sregex_iterator nameIt{list.begin(), list.end(), name}; nameIt != std::sregex_iterator{}; ++nameIt) {
            names.insert(nameIt->str());
        }
    }
    return contract;
}

std::vector<std::string> FindProblems(const std::string& header, const std::string& code) {
    std::vector<std::string> problems{};
    Names unknownCalls{};
    const auto access{FindAccesses(code, unknownCalls)};
    const auto contract{FindContract(header)};
    for (const auto& callee : unknownCalls) {
        problems.push_back("what does " + callee + "() access? Add it to KnownHelpers");
    }
    for (const auto& name : access.Writes) {
        if (!contract.Writes.contains(name)) {
            problems.push_back(name + " is written but not declared");
        }
    }
    for (const auto& name : access.Reads) {
        if (!contract.Reads.contains(name) && !contract.Writes.contains(name)) {
            problems.push_back(name + " is read but not declared");
        }
    }
    for (const auto& name : contract.Writes) {
        if (!access.Writes.contains(name)) {
            problems.push_back(name + " is declared as written but it is not");
        }
    }
    for (const auto& name : contract.Reads) {
        if (!access.Reads.contains(name) && !access.Writes.contains(name)) {
            problems.push_back(name + " is declared as read but it is not");
        }
    }
    return problems;
}

}

TEST(SystemContracts, AreTrue) {
    const auto files{SourceFiles::ReadSystems()};
    int systemCount{0};
    for (const auto& header : files) {
        if (header.Path.extension() != ".h") {
            continue;
        }
        auto codePath{header.Path};
        codePath.replace_extension(".cpp");
        const auto code{std::ranges::find(files, codePath, &SourceFiles::SourceFile::Path)};
        ASSERT_NE(code, files.end()) << header.Path.string();
        EXPECT_THAT(FindProblems(header.Text, code->Text), IsEmpty()) << header.Path.string();
        ++systemCount;
    }
    EXPECT_GT(systemCount, 10);
}

// ---------------------------------------------------------------------------------------------------------------------
// The check itself
// ---------------------------------------------------------------------------------------------------------------------

TEST(SystemContracts, WhatIsAccessedMustBeDeclared) {
    EXPECT_THAT(FindProblems("// reads: A\n// writes: B\n", "registry.view<const A, B>();"), IsEmpty());
    EXPECT_THAT(FindProblems("// reads: A\n", "registry.view<const A, B>();"), UnorderedElementsAre("B is written but not declared"));
    EXPECT_THAT(FindProblems("// writes: B\n", "registry.view<const A, B>();"), UnorderedElementsAre("A is read but not declared"));
    EXPECT_THAT(FindProblems("// reads: A\n", "registry.get<A>(entity);"), UnorderedElementsAre("A is written but not declared"));
    EXPECT_THAT(FindProblems("// reads: A\n", "registry.emplace_or_replace<A>(entity);"), UnorderedElementsAre("A is written but not declared"));
    EXPECT_THAT(FindProblems("", "registry.view<const X>(entt::exclude<N::A>); // get<B>"), UnorderedElementsAre("A is read but not declared", "X is read but not declared"));
    EXPECT_THAT(FindProblems("", "registry.ctx().find<const A>();"), UnorderedElementsAre("A is read but not declared"));
}

TEST(SystemContracts, WhatIsDeclaredMustBeAccessed) {
    EXPECT_THAT(FindProblems("// reads: A, B\n// writes: C\n", "registry.view<const A>();"),
                UnorderedElementsAre("B is declared as read but it is not", "C is declared as written but it is not"));
    EXPECT_THAT(FindProblems("// writes: A\n", "registry.view<const A>();"), UnorderedElementsAre("A is declared as written but it is not"));
}

TEST(SystemContracts, StoragesAreReadOnlyWhenTheyAreConst) {
    EXPECT_THAT(FindProblems("// reads: A\n// writes: B, Named\n",
                             "const auto& a{registry.storage<A>()}; auto& b{registry.storage<B>()}; auto& c{registry.storage<entt::reactive>(Named)};"),
                IsEmpty());
    EXPECT_THAT(FindProblems("// reads: A\n", "auto& a{registry.storage<A>()};"), UnorderedElementsAre("A is written but not declared"));
}

TEST(SystemContracts, WhatAViewIsDrawnOnCounts) {
    EXPECT_THAT(FindProblems("", "context.Targets.Prepare(drawn.View.Output, drawn.Output).Bind();"), UnorderedElementsAre("SceneTarget is written but not declared"));
    EXPECT_THAT(FindProblems("", "context.Targets.Find(drawn.View.Output);"), UnorderedElementsAre("SceneTarget is read but not declared"));
    EXPECT_THAT(FindProblems("", "drawn.Output.BindWithoutClearing();"), UnorderedElementsAre("Framebuffer is written but not declared"));
}

TEST(SystemContracts, NotesAndSeveralLinesAreAllowed) {
    EXPECT_THAT(FindProblems("// Text.\n// reads: A (a note, with a comma),\n//        B\n// writes: C (resource)\nvoid Update();\n", "view<const A, const B, C>();"), IsEmpty());
}

TEST(SystemContracts, WhatHelpersAccessCounts) {
    EXPECT_THAT(FindProblems("", "EditorSelection::Select(registry, hit->Entity);"), UnorderedElementsAre("SelectedTag is written but not declared"));
    EXPECT_THAT(FindProblems("// writes: RelativeTransform, TransformDirtyFlag\n", "TransformUtils::SetRelativeTransform(registry, entity, GetTransform(entity));"), IsEmpty());
}

TEST(SystemContracts, UnknownHelpersAreReported) {
    EXPECT_THAT(FindProblems("", "Mystery::Do(entity, GetNumber(1), registry);"), UnorderedElementsAre("what does Mystery::Do() access? Add it to KnownHelpers"));
    EXPECT_THAT(FindProblems("", "void Local(entt::registry& registry) {}\nvoid f() { Local(registry); }"), IsEmpty());
}
