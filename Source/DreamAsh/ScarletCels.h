#pragma once
// A hair-brushing gesture with a pause at the temple and a longer settling hold.
// Both character select and combat sample this exposure on their own 60 Hz clock.
namespace ScarletCels
{
	inline int32 Idle(int32 Frame)
	{
		const int32 T=Frame%108;
		return T<30 ? 0 : T<38 ? 1 : T<46 ? 2 : T<66 ? 3 : T<75 ? 2 : T<84 ? 1 : 0;
	}
}
