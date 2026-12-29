#pragma once
#include "DreamAshTypes.h"

namespace ViardicDialogue
{
    using Id=EDreamAshCharacterId;
    inline bool Includes(Id A,Id B){return A==Id::Viardic || B==Id::Viardic;}
    // Let his opponent speak first. Silence is a deliberate subtitle.
    inline int Side(Id A,int Turn){return A==Id::Viardic?1-Turn:Turn;}
    inline const TCHAR* Opening(Id A,Id B,int V,int Turn)
    {
        static const TCHAR* Lines[][4][2]={
            {
                {TEXT("Viardic! You came. Did you get my roses?"),TEXT("All three hundred.")},
                {TEXT("When the last human falls, we could rule together."),TEXT("A petty war for an empty throne.")},
                {TEXT("You keep sparing them. What have they ever done for you?"),TEXT("Nothing. That's the point.")},
                {TEXT("Is that a new cloak? You look quite handsome in it."),TEXT("...")}
            },{
                {TEXT("Stand aside. There are people behind you."),TEXT("I know.")},
                {TEXT("Will you renounce the hunt?"),TEXT("I never joined it.")},
                {TEXT("Your blade is very still."),TEXT("Yours isn't.")},
                {TEXT("One round before sunrise?"),TEXT("One.")}
            },{
                {TEXT("HOSTILE INTENT UNDETECTED."),TEXT("Good.")},
                {TEXT("IDENTIFY YOUR TARGET."),TEXT("Your left hinge.")},
                {TEXT("SURRENDER YOUR WEAPON."),TEXT("...")},
                {TEXT("CIVILIANS EVACUATED."),TEXT("Then we can begin.")}
            },{
                {TEXT("A king would make a lovely puppet."),TEXT("Ask someone else.")},
                {TEXT("Don't you ever dance?"),TEXT("Only by choice.")},
                {TEXT("Careful. Those threads are expensive."),TEXT("Were.")},
                {TEXT("Give us a smile, Your Majesty."),TEXT("...")}
            },{
                {TEXT("What brings a vampire to my church?"),TEXT("The acoustics.")},
                {TEXT("The village is under my protection."),TEXT("And mine.")},
                {TEXT("Will you answer for her crimes?"),TEXT("Ask her.")},
                {TEXT("A quiet confession, then?"),TEXT("...")}
            },{
                {TEXT("Someone paid double for your head."),TEXT("Get paid first.")},
                {TEXT("See me draw?"),TEXT("Twice.")},
                {TEXT("Any last words?"),TEXT("...")},
                {TEXT("Your admirer put a bounty on me."),TEXT("I'll speak to her.")}
            },{
                {TEXT("..."),TEXT("...")},
                {TEXT("A reflection."),TEXT("Unlikely.")},
                {TEXT("You have my sword."),TEXT("Check your hand.")},
                {TEXT("After you."),TEXT("After you.")}
            }
        };
        return Lines[int(A==Id::Viardic?B:A)][FMath::Clamp(V,0,3)][Turn];
    }
    inline const TCHAR* Finish(Id Winner,Id Loser,int Variant,bool Match)
    {
        const int V=FMath::Clamp(Variant,0,2);
        static const TCHAR* Round[]={TEXT("Again."),TEXT("Your wrist."),TEXT("...")};
        static const TCHAR* End[]={TEXT("Leave the humans out of it."),TEXT("That will do."),TEXT("...")};
        static const TCHAR* Carmilla[]={TEXT("Dinner at sundown, then?"),TEXT("Did you see that, Viardic?"),TEXT("You let me win. Didn't you?")};
        static const TCHAR* Rivals[]={TEXT("That was close."),TEXT("I found an opening."),TEXT("Even a king can fall.")};
        if(Winner==Id::Carmilla)return Carmilla[V];
        if(Winner!=Id::Viardic)return Rivals[V];
        if(Loser==Id::Carmilla && Match && V==1)return TEXT("The roses can stay.");
        return Match?End[V]:Round[V];
    }
}
