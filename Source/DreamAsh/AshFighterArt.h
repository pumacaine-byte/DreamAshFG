#pragma once

// Presentation only. Keep the simulation, authored sprite registrations,
// world-space projectiles and stage separate from the roster's display size.
namespace AshFighterArt
{
	inline constexpr float Scale = 1.10f;

	// All three production canvases use the same registration line
	// (744/768, 930/960 and 992/1024). Airborne poses keep their authored lift.
	inline constexpr float FloorFraction = 31.f / 32.f;
}
