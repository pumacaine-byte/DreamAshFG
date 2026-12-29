#pragma once
#include "DreamAshTypes.h"

// Yuriho keeps the job description short. Each exchange can start on either side.
// The first line in each pair belongs to her. The second belongs to her rival.
namespace YurihoDialogue
{
	using Id=EDreamAshCharacterId;
	inline bool Includes(Id A,Id B){return A==Id::Yuriho || B==Id::Yuriho;}
	inline int Side(Id P1,Id P2,int Turn)
	{
		return P2==Id::Yuriho && P1!=Id::Yuriho?1-Turn:Turn;
	}
	inline const TCHAR* Opening(Id P1,Id P2,int Variant,int Turn)
	{
		static const TCHAR* Lines[DreamAshRosterSize][4][2]={
			{
				{TEXT("Three nights on a roof. You were meant to sleep in daylight."),TEXT("And miss watching you change rooftops every hour?")},
				{TEXT("I was told you'd be alone."),TEXT("Oh, the bats count as staff.")},
				{TEXT("Your invitation said dinner. I read the fine print."),TEXT("How clever. You brought your own cutlery.")},
				{TEXT("I charge double after midnight."),TEXT("Then do hurry. Dawn costs me dearly.")}
			},
			{
				{TEXT("I only came to return the bell."),TEXT("You might have left the roof attached.")},
				{TEXT("I was paid to follow you. Someone else was paid to follow me."),TEXT("Then we should give them a convincing fight.")},
				{TEXT("You saw me on the train?"),TEXT("Your shadow bowed at the shrine. You forgot.")},
				{TEXT("My client lied about the wooden arms."),TEXT("You should hear what he told me about you.")}
			},
			{
				{TEXT("They said the lock was mechanical."),TEXT("Correct. I am the lock.")},
				{TEXT("That crate was empty when I signed for it."),TEXT("Cargo status updated. I woke up.")},
				{TEXT("I have a permit."),TEXT("That is a receipt for two bowls of noodles.")},
				{TEXT("Tell me you have a quiet mode."),TEXT("Silent alarm activated. You have ten seconds.")}
			},
			{
				{TEXT("Get your puppets out of my shadow."),TEXT("But she asked them to dance!")},
				{TEXT("One of yours just picked my pocket."),TEXT("Oh, darling. You should count your knives, too.")},
				{TEXT("You put a bounty on yourself?"),TEXT("It was the only way to get an appointment.")},
				{TEXT("I'm here to collect a lost little girl."),TEXT("And what did she tell you about her two brothers?")}
			},
			{
				{TEXT("Father, how much of a confession stays private?"),TEXT("That depends. Is that my collection box?")},
				{TEXT("I need sanctuary until the last train."),TEXT("Show me what is chasing you.")},
				{TEXT("That prophecy had better be wrong."),TEXT("I left the ending out. You get to write that part.")},
				{TEXT("Those bells weren't supposed to ring."),TEXT("Neither was that blade supposed to leave its sheath.")}
			},
			{
				{TEXT("I told you to wait by the station."),TEXT("You did. Which of us walked away?")},
				{TEXT("One of us is going to have to quit."),TEXT("Fine. You tell the landlord.")},
				{TEXT("What did they offer you?"),TEXT("Half. I had a feeling about the other half.")},
				{TEXT("Two signatures. One contract."),TEXT("And neither of us thought to get a deposit.")}
			}
		};
		const int Rival=int(P1==Id::Yuriho?P2:P1);
		return Lines[Rival][FMath::Clamp(Variant,0,3)][Turn==0?0:1];
	}
	inline const TCHAR* Finish(Id Winner,Id Loser,int Variant,bool Match)
	{
		static const TCHAR* First[DreamAshRosterSize]={
			TEXT("Next time I bring garlic."), TEXT("I owe you a tile. Possibly a roof."),
			TEXT("Delivery refused."),TEXT("Give me back my wallet."),TEXT("I'll light a candle on my way out."),
			TEXT("All right. We split the rent.")
		};
		static const TCHAR* Last[DreamAshRosterSize]={
			TEXT("Your blood is warm for someone who hides in shadows."),
			TEXT("The next time you need help, use the front gate."),
			TEXT("Trespasser detained. Returning noodles to owner."),
			TEXT("I'll give your shadow back tomorrow. Probably."),
			TEXT("Whatever they paid you, your life is worth more."),
			TEXT("The client hired both of us. We're going back together.")
		};
		static const TCHAR* Round[]={
			TEXT("Still time to catch the train."),TEXT("I liked this coat, too."),TEXT("One more. Then I want names.")
		};
		static const TCHAR* OtherRound[]={
			TEXT("Your shadow gave you away."),TEXT("Up, mercenary. We have unfinished business."),TEXT("One step ahead of you, Yuriho.")
		};
		const int V=FMath::Clamp(Variant,0,2);
		if(!Match)return Winner==Id::Yuriho?Round[V]:OtherRound[V];
		if(Winner!=Id::Yuriho)return Last[int(Winner)];
		if(V==0)return First[int(Loser)];
		return V==1?TEXT("I missed the last train. The client can pay for a cab."):
			TEXT("Of course the address is fake. Why is the address always fake?");
	}
}
