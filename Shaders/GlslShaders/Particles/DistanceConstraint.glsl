// A distance constraint, as DistanceConstraint in Physics/Particles/ParticleSolver.h.

struct DistanceConstraint {
    uint First;
    uint Second;
    float RestLength;
    float Compliance;
};
