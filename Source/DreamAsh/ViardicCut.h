#pragma once
#include <cmath>
#include "AshFighterArt.h"

// Shared timeline for the somersault, steel, cutting edge and its canvas trail.
// Positions are relative to the airborne fighter's foot registration, Y up.
namespace ViardicCut
{
    inline constexpr int Windup=8, Active=8, Recover=12;
    inline constexpr float BladeLength=873.f*.538f*AshFighterArt::Scale/2.5f;
    inline constexpr double PivotX=28., PivotY=188., Handle=58., Tip=264.;
    inline double Degrees(double Beat)
    {
        const double U=Beat/7.;
        return 32.+112.*U-3.2*std::sin(6.28318530718*U);
    }
    inline double Angle(double Beat){return Degrees(Beat)*.0174532925199433;}
    struct Sweep {double X,Y,HalfWidth,HalfHeight;};
    inline Sweep Edge(int Beat)
    {
        const double A=Angle(Beat), X=std::cos(A), Z=-std::sin(A);
        // Cover the sharpened portion of the blade with a small allowance
        // for the distance travelled between two consecutive 60 Hz samples.
        return {PivotX+175.*X,PivotY+175.*Z,83.*std::abs(X)+24.,83.*std::abs(Z)+23.};
    }
}
