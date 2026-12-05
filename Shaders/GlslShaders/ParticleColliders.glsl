// The contacts of a particle with the planes and the solids, as in ContactSolver, for the shaders that end a substep.

// The planes, PlaneSize elements each, then the solids, SolidSize each: one buffer, as the contact shaders have no room for
// another.
// A plane: normal and distance (stays where dot(normal, position) + distance >= radius); then its speed along the normal at a
// position: dot(xyz, position) + w.
// A solid: center and kind; rotation; half sides, or radius in x and half axis in y for a capsule, scale in x and tree root in
// y for a mesh; velocity; angular velocity.
layout (std430, binding = 5) readonly buffer Colliders { vec4 colliders[]; };

const uint PlaneSize = 2;
const uint SolidSize = 5;
// As SolidKind.
const float Sphere = 0.0;
const float Box = 1.0;
const float Capsule = 2.0;
const float Mesh = 3.0;

// The trees of the meshes one after the other, as TriangleBvh: two texels for each node (lower corner + First, upper corner +
// Count), three for each triangle. Buffer textures: no room for another storage buffer. Numbered across all the meshes.
uniform samplerBuffer MeshNodes;
uniform samplerBuffer MeshVertices;

// How deep the search of a tree goes: as StackSize of TriangleBvh.cpp.
const int MeshStackSize = 32;

// The largest number: how far a mesh with nothing near is.
const float NothingNear = 3.402823466e38;

uniform uint PlaneCount;
uniform uint SolidCount;
uniform float SubstepSeconds;
// How far leaving an overlap that was already there may take a particle, as a motion.
uniform float Allowance;
// Slower impacts do not bounce.
uniform float RestingSpeed;
uniform float Restitution;
// How hard a contact holds what slides along it, of how hard it pushes.
uniform float Friction;

// The colliders that a particle can touch in a substep and have its speed set by: the ones beyond these still push it out.
const uint MaxTouchedColliders = 8;

// The colliders that pushed a particle in this substep.
struct TouchedColliders {
    uint Count;
    // Out of each, where the particle was.
    vec3 Normals[MaxTouchedColliders];
    // How fast the particle was leaving each (negative: coming) before it pushed, and how fast its surface goes.
    float SpeedsBefore[MaxTouchedColliders];
    float SurfaceSpeeds[MaxTouchedColliders];
};

// Coulomb friction in positions (Macklin 2014), as SlideTakenBack of ContactSolver.cpp. slide: along the surface in this
// substep. hold: friction times depth. Returns how much of slide to undo: all of it within hold, else hold along it.
vec3 SlideTakenBack(const vec3 slide, const float hold) {
    const float slid = length(slide);
    return slid > hold ? slide * (hold / slid) : slide;
}

vec3 Rotate(const vec4 rotation, const vec3 vector) {
    return vector + 2.0 * cross(rotation.xyz, cross(rotation.xyz, vector) + rotation.w * vector);
}

// The point of triangle abc that is the nearest to point: the same steps as FindClosestPointOnTriangle() of TriangleBvh.cpp.
vec3 ClosestPointOnTriangle(const vec3 point, const vec3 a, const vec3 b, const vec3 c) {
    const vec3 ab = b - a;
    const vec3 ac = c - a;
    const vec3 ap = point - a;
    const float d1 = dot(ab, ap);
    const float d2 = dot(ac, ap);
    if (d1 <= 0.0 && d2 <= 0.0) {
        return a;
    }
    const vec3 bp = point - b;
    const float d3 = dot(ab, bp);
    const float d4 = dot(ac, bp);
    if (d3 >= 0.0 && d4 <= d3) {
        return b;
    }
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
        return a + ab * (d1 / (d1 - d3));
    }
    const vec3 cp = point - c;
    const float d5 = dot(ab, cp);
    const float d6 = dot(ac, cp);
    if (d6 >= 0.0 && d5 <= d6) {
        return c;
    }
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
        return a + ac * (d2 / (d2 - d6));
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0 && d4 - d3 >= 0.0 && d5 - d6 >= 0.0) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    const float denominator = 1.0 / (va + vb + vc);
    return a + ab * (vb * denominator) + ac * (vc * denominator);
}

// How far from a box a point is, squared: 0 inside it.
float SquaredDistanceToBox(const vec3 point, const vec3 lower, const vec3 upper) {
    const vec3 outside = max(max(lower - point, point - upper), 0.0);
    return dot(outside, outside);
}

// As TriangleBvh::FindClosest(), in the space of the mesh. root: the first node of its tree.
bool FindClosestOnMesh(const int root, const vec3 point, const float maxDistance, out vec3 closest, out vec3 triangleNormal) {
    float nearestSquared = maxDistance * maxDistance;
    bool isFound = false;
    int stack[MeshStackSize];
    int stackSize = 0;
    stack[stackSize++] = root;
    while (stackSize > 0) {
        const int index = stack[--stackSize];
        const vec4 lowerAndFirst = texelFetch(MeshNodes, 2 * index);
        const vec4 upperAndCount = texelFetch(MeshNodes, 2 * index + 1);
        if (SquaredDistanceToBox(point, lowerAndFirst.xyz, upperAndCount.xyz) >= nearestSquared) {
            continue;
        }
        if (upperAndCount.w > 0.0) {
            const int first = int(lowerAndFirst.w);
            for (int triangle = first; triangle < first + int(upperAndCount.w); ++triangle) {
                const vec3 a = texelFetch(MeshVertices, 3 * triangle).xyz;
                const vec3 b = texelFetch(MeshVertices, 3 * triangle + 1).xyz;
                const vec3 c = texelFetch(MeshVertices, 3 * triangle + 2).xyz;
                const vec3 onTriangle = ClosestPointOnTriangle(point, a, b, c);
                const vec3 offset = point - onTriangle;
                const float squared = dot(offset, offset);
                if (squared < nearestSquared) {
                    nearestSquared = squared;
                    closest = onTriangle;
                    triangleNormal = normalize(cross(b - a, c - a));
                    isFound = true;
                }
            }
            continue;
        }
        // The nearer child last, so that it is searched first.
        const int left = index + 1;
        const int right = int(lowerAndFirst.w);
        const float leftSquared = SquaredDistanceToBox(point, texelFetch(MeshNodes, 2 * left).xyz, texelFetch(MeshNodes, 2 * left + 1).xyz);
        const float rightSquared = SquaredDistanceToBox(point, texelFetch(MeshNodes, 2 * right).xyz, texelFetch(MeshNodes, 2 * right + 1).xyz);
        if (stackSize + 2 > MeshStackSize) {
            continue;
        }
        if (leftSquared < rightSquared) {
            stack[stackSize++] = right;
            stack[stackSize++] = left;
        } else {
            stack[stackSize++] = left;
            stack[stackSize++] = right;
        }
    }
    return isFound;
}

// As FindSurface() of Solid.cpp: the way out, and the distance to the surface, negative inside. A mesh has no inside: the
// plane through its nearest point to where the point was before motion. reach: how far beyond that motion it is looked for.
vec4 FindSurface(const uint solid, const vec3 point, const vec3 motion, const float reach) {
    if (colliders[solid].w == Mesh) {
        const vec4 rotation = colliders[solid + 1];
        const float scale = colliders[solid + 2].x;
        // Where it was, in the space of the mesh.
        const vec3 before = point - motion;
        const vec3 local = Rotate(vec4(-rotation.xyz, rotation.w), before - colliders[solid].xyz) / scale;
        vec3 closest;
        vec3 triangleNormal;
        if (!FindClosestOnMesh(int(colliders[solid + 2].y), local, (length(motion) + reach) / scale, closest, triangleNormal)) {
            return vec4(0.0, 1.0, 0.0, NothingNear);
        }
        const vec3 onTheMesh = colliders[solid].xyz + Rotate(rotation, closest * scale);
        const vec3 away = before - onTheMesh;
        const float distanceAway = length(away);
        // It was on the surface: no side to tell, so the one its triangle faces.
        const vec3 normal = distanceAway > 0.0 ? away / distanceAway : Rotate(rotation, triangleNormal);
        return vec4(normal, dot(normal, point - onTheMesh));
    }
    const vec3 fromCenter = point - colliders[solid].xyz;
    if (colliders[solid].w == Sphere) {
        const float distanceFromCenter = length(fromCenter);
        return vec4(distanceFromCenter > 0.0 ? fromCenter / distanceFromCenter : vec3(0.0, 1.0, 0.0), distanceFromCenter - colliders[solid + 2].x);
    }
    // In the space of the solid, where its sides are along the axes.
    const vec4 rotation = colliders[solid + 1];
    const vec3 local = Rotate(vec4(-rotation.xyz, rotation.w), fromCenter);
    if (colliders[solid].w == Capsule) {
        // From the point of its axis that is the nearest: a sphere around it.
        const float halfLength = colliders[solid + 2].y;
        const vec3 fromAxis = local - vec3(0.0, clamp(local.y, -halfLength, halfLength), 0.0);
        const float distanceFromAxis = length(fromAxis);
        return vec4(Rotate(rotation, distanceFromAxis > 0.0 ? fromAxis / distanceFromAxis : vec3(1.0, 0.0, 0.0)), distanceFromAxis - colliders[solid + 2].x);
    }
    // How far beyond each pair of faces the point is: negative between the two.
    const vec3 beyond = abs(local) - colliders[solid + 2].xyz;
    const vec3 outside = max(beyond, 0.0);
    const float distanceOutside = length(outside);
    if (distanceOutside > 0.0) {
        // Outside: away from the point of the box that is the nearest, on a face, an edge or a corner.
        return vec4(Rotate(rotation, sign(local) * outside / distanceOutside), distanceOutside);
    }
    // Inside: out of the face that is the nearest.
    const int axis = beyond.x > beyond.y ? (beyond.x > beyond.z ? 0 : 2) : (beyond.y > beyond.z ? 1 : 2);
    vec3 normal = vec3(0.0);
    normal[axis] = local[axis] < 0.0 ? -1.0 : 1.0;
    return vec4(Rotate(rotation, normal), beyond[axis]);
}

// A collider pushes a particle out of it.
// separation: < 0. surfaceSpeed: of the surface along normal. surfaceVelocity: of the surface along itself. leavingTravel: the
// most an old overlap is left by in a substep.
void PushOut(const vec3 normal, const float separation, const float surfaceSpeed, const vec3 surfaceVelocity, const float leavingTravel, inout vec3 position,
             inout vec3 correction, const vec3 velocity, inout TouchedColliders touched) {
    if (touched.Count < MaxTouchedColliders) {
        touched.Normals[touched.Count] = normal;
        touched.SpeedsBefore[touched.Count] = dot(normal, velocity) - surfaceSpeed;
        touched.SurfaceSpeeds[touched.Count] = surfaceSpeed;
        ++touched.Count;
    }
    // The overlap made by the motion of this substep is stopped; the old one is only left, by leavingTravel at most (Macklin 2019
    // eq. 10).
    const float stopped = clamp((Allowance + surfaceSpeed * SubstepSeconds - dot(normal, velocity * SubstepSeconds + correction)) / -separation, 0.0, 1.0);
    position += (-separation * stopped + min(-separation * (1.0 - stopped), leavingTravel)) * normal;
    correction -= stopped * separation * normal;

    // What it slid along the surface in this substep is taken back.
    const vec3 slide = velocity * SubstepSeconds + correction - surfaceVelocity * SubstepSeconds;
    const vec3 back = SlideTakenBack(slide - dot(slide, normal) * normal, Friction * -separation);
    position -= back;
    correction -= back;
}

// The planes and then the solids push a particle out of them, one after the other.
// correction: how much its motion was changed in this substep, added to. radius: 0 if it does not collide.
void PushOutOfColliders(inout vec3 position, inout vec3 correction, const vec3 velocity, const float radius, const float leavingTravel,
                        out TouchedColliders touched) {
    touched.Count = 0;
    if (radius <= 0.0) {
        return;
    }
    for (uint plane = 0; plane < PlaneCount; ++plane) {
        const vec4 normalAndDistance = colliders[PlaneSize * plane];
        const float separation = dot(normalAndDistance.xyz, position) + normalAndDistance.w - radius;
        if (separation < 0.0) {
            // A plane that moves: how fast its surface comes, where the particle is. Along itself, a plane does not move.
            const vec4 speed = colliders[PlaneSize * plane + 1];
            PushOut(normalAndDistance.xyz, separation, dot(speed.xyz, position) + speed.w, vec3(0.0), leavingTravel, position, correction, velocity, touched);
        }
    }
    for (uint index = 0; index < SolidCount; ++index) {
        const uint solid = PlaneSize * PlaneCount + SolidSize * index;
        // A solid that moves and turns: how its surface goes where the particle is.
        const vec3 surfaceVelocity = colliders[solid + 3].xyz + cross(colliders[solid + 4].xyz, position - colliders[solid].xyz);
        // How the particle moved in this substep, as the solid saw it: what tells the sides of a mesh.
        const vec4 normalAndDistance = FindSurface(solid, position, velocity * SubstepSeconds + correction - surfaceVelocity * SubstepSeconds, radius);
        const float separation = normalAndDistance.w - radius;
        if (separation < 0.0) {
            PushOut(normalAndDistance.xyz, separation, dot(normalAndDistance.xyz, surfaceVelocity), surfaceVelocity, leavingTravel, position, correction, velocity,
                    touched);
        }
    }
}

// The colliders that a particle touched set its speed along their normals.
// velocity: what the particle did in this substep, with what stopped it.
void SetSpeedsAlongColliders(inout vec3 velocity, const TouchedColliders touched) {
    for (uint index = 0; index < touched.Count; ++index) {
        const vec3 normal = touched.Normals[index];
        const float normalSpeed = dot(normal, velocity) - touched.SurfaceSpeeds[index];
        // Coming: it bounces back by the restitution. Already leaving: it goes on as it was, the push does not add to it.
        const bool isImpact = touched.SpeedsBefore[index] < -RestingSpeed;
        const float wantedSpeed = isImpact ? -Restitution * touched.SpeedsBefore[index] : max(touched.SpeedsBefore[index], 0.0);
        velocity += (wantedSpeed - normalSpeed) * normal;
    }
}
