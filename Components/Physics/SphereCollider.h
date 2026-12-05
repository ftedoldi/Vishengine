#pragma once

// A sphere that the particles cannot go into, around the position of its entity. It follows its entity: what it meets on the way gets
// its motion, and what lies on it is carried by it.
struct SphereCollider {
    // In the space of the entity: as large as the scale of the entity makes it.
    float Radius{0.5f};
};
