#pragma once
#include "DreamAshTypes.h"
#include "AshSignals.h"
namespace AshShow
{
    inline Art Projectile(const FDreamAshMoveDef& m)
    {
        if(m.MoveId=="AltSuper")return Art::Alt;
        const FName p=m.Pattern;
        if(p=="Fuma")return Art::Shuriken;
        if(p=="Kunai" || p=="ScatterKnife")return Art::Knife;
        if(p=="Blood")return Art::Blood;
        if(p=="Seal")return Art::Seal;
        if(p=="Dive")return Art::Dive;
        if(p=="Cat")return Art::Cat;
        if(p=="Bat")return Art::Bat;
        if(p=="Rat")return Art::Rat;
        if(p=="Plate")return Art::Plate;
        if(p=="Quake")return Art::Wave;
        if(p=="Rain")return Art::Dusk;
        if(p=="Lance")return Art::Lance;
        if(p=="Thorn")return Art::Briar;
        if(p=="Plunge")return Art::Plunge;
        if(p=="Cross" || p=="Decree")return Art::Cross;
        if(p=="Orbit")return Art::Sanctuary;
        if(p=="Fire")return Art::Pyre;
        if(m.bAccelerates)return m.ProjectileSpeed.Y>0?Art::Ascent:Art::Seed;
        if(m.MoveId=="6S1")return Art::Meridian;
        return Art::None;
    }
}
