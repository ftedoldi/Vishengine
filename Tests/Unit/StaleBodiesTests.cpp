#include "Components/Physics/PhysicsEffectTag.h"
#include "Components/Physics/Rope.h"
#include "Core/Physics/StaleBodies.h"

#include <entt/entt.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace {

struct Body {
    int Place{};

    bool operator==(const Body&) const = default;
};

class StaleBodiesTest : public testing::Test {
protected:
    entt::entity MakeRope(const int place) {
        const auto entity{Registry.create()};
        Registry.emplace<Rope>(entity);
        Registry.emplace<Body>(entity, place);
        return entity;
    }

    entt::registry Registry{};
    StaleBodies<Body> Stale{Registry};
};

}

TEST_F(StaleBodiesTest, WhatNobodyChangedStays) {
    const auto rope{MakeRope(1)};
    EXPECT_THAT(Stale.Take(), IsEmpty());
    EXPECT_TRUE(Registry.all_of<Body>(rope));
}

TEST_F(StaleBodiesTest, AnObjectThatIsGoneIsGivenOnce) {
    const auto rope{MakeRope(1)};
    const auto other{MakeRope(2)};
    Registry.destroy(rope);
    Registry.remove<Body>(other);
    EXPECT_THAT(Stale.Take(), UnorderedElementsAre(Body{1}, Body{2}));
    EXPECT_THAT(Stale.Take(), IsEmpty());
}

TEST_F(StaleBodiesTest, AnObjectThatChangedLosesItsBodyToBeMadeAgain) {
    const auto longer{MakeRope(1)};
    const auto effect{MakeRope(2)};
    const auto noRope{MakeRope(3)};
    Registry.patch<Rope>(longer, [](Rope& rope) { rope.Length *= 2.f; });
    Registry.emplace<PhysicsEffectTag>(effect);
    Registry.remove<Rope>(noRope);
    EXPECT_THAT(Stale.Take(), UnorderedElementsAre(Body{1}, Body{2}, Body{3}));
    EXPECT_FALSE((Registry.any_of<Body>(longer) || Registry.any_of<Body>(effect) || Registry.any_of<Body>(noRope)));
}

TEST_F(StaleBodiesTest, AnObjectThatChangedTwiceAndIsGoneIsGivenOnce) {
    const auto rope{MakeRope(1)};
    Registry.patch<Rope>(rope);
    Registry.patch<Rope>(rope);
    Registry.destroy(rope);
    EXPECT_THAT(Stale.Take(), UnorderedElementsAre(Body{1}));
}

TEST_F(StaleBodiesTest, AnObjectWithoutABodyThatChangesIsNotGiven) {
    const auto rope{Registry.create()};
    Registry.emplace<Rope>(rope);
    Registry.patch<Rope>(rope);
    EXPECT_THAT(Stale.Take(), IsEmpty());
}
