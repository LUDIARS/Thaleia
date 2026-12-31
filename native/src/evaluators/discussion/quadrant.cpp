// Domain: discussion-matrix
#include "evaluators/discussion/quadrant.h"

#include "support/number.h"

#include <algorithm>
#include <cmath>

namespace thaleia::evaluators {

using initiative::Quadrant;

double clamp_axis(double value) {
    return std::isfinite(value) ? std::clamp(support::round_to_thousandth(value), -1.0, 1.0) : 0;
}

Quadrant quadrant_of(double feasibility, double experience_value) {
    const bool is_feasible = clamp_axis(feasibility) >= 0;
    if (clamp_axis(experience_value) >= 0) return is_feasible ? Quadrant::I : Quadrant::II;
    return is_feasible ? Quadrant::III : Quadrant::IV;
}

initiative::QuadrantCounts count_quadrants(
    std::span<const initiative::PersonaEvaluation> personas) {
    initiative::QuadrantCounts counts;
    for (const initiative::PersonaEvaluation& persona : personas) {
        switch (persona.quadrant) {
            case Quadrant::I: ++counts.i; break;
            case Quadrant::II: ++counts.ii; break;
            case Quadrant::III: ++counts.iii; break;
            case Quadrant::IV: ++counts.iv; break;
        }
    }
    return counts;
}

bool has_majority(const initiative::QuadrantCounts& counts) {
    return counts.i > counts.ii + counts.iii + counts.iv;
}

} // namespace thaleia::evaluators
