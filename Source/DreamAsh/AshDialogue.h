#pragma once

#include "CoreMinimal.h"
#include "DreamAshFighter.h"
#include "YurihoDialogue.h"
#include "ViardicDialogue.h"

/** Auto-generated from Pipeline/dialogue_script.py — 350 unique lore-accurate voice lines:
 *  - 4 paired back-and-forth opening conversations per (P1, P2) matchup (200 lines), including confused mirror matches
 *  - 3 distinct mid-match Round Finish lines per (Winner, Loser) (75 lines)
 *  - 3 distinct 2-round Match Victory lines per (Winner, Loser) (75 lines)
 */
namespace AshDialogue
{
	constexpr int32 NumIntroVariants = 4;
	constexpr int32 NumRoundWinVariants = 3;
	constexpr int32 NumMatchWinVariants = 3;

	inline int Speaker(EDreamAshCharacterId A,EDreamAshCharacterId B,int Turn)
	{
		return ViardicDialogue::Includes(A,B)?ViardicDialogue::Side(A,Turn):YurihoDialogue::Side(A,B,Turn);
	}

	inline const TCHAR* FighterKey(EDreamAshCharacterId Id)
	{
		switch (Id)
		{
		case EDreamAshCharacterId::Carmilla: return TEXT("carmilla");
		case EDreamAshCharacterId::Reiju:    return TEXT("reiju");
		case EDreamAshCharacterId::Mule:     return TEXT("mule");
		case EDreamAshCharacterId::Ludora:   return TEXT("ludora");
		case EDreamAshCharacterId::Yuriho:   return TEXT("yuriho");
		case EDreamAshCharacterId::Viardic:  return TEXT("viardic");
		case EDreamAshCharacterId::David:    return TEXT("david");
		default:                             return TEXT("reiju");
		}
	}

	inline int32 FighterIndex(EDreamAshCharacterId Id)
	{
		return FMath::Clamp(static_cast<int32>(Id), 0, DreamAshRosterSize-1);
	}

	/** Audio key for P1 opener (Turn=0 -> _a) or P2 reply (Turn=1 -> _b) of paired conversation Variant (0..3). */
	inline FString IntroChatVoiceKey(EDreamAshCharacterId P1, EDreamAshCharacterId P2, int32 Variant, int32 Turn)
	{
		const int32 V = FMath::Clamp(Variant, 0, NumIntroVariants - 1);
		if(ViardicDialogue::Includes(P1,P2))return FString();
		if(YurihoDialogue::Includes(P1,P2))
		{
			const int Rival=int(P1==EDreamAshCharacterId::Yuriho?P2:P1);
			if(Turn==0)return FString::Printf(TEXT("vo_yuriho_open_%d"),4*Rival+V);
			if(P1==P2)return FString::Printf(TEXT("vo_yuriho_open_%d"),24+V);
			return FString();
		}
		return FString::Printf(TEXT("vo_chat_%s_vs_%s_v%d_%c"), FighterKey(P1), FighterKey(P2), V, Turn == 0 ? TEXT('a') : TEXT('b'));
	}

	inline FString RoundWinVoiceKey(EDreamAshCharacterId Winner, EDreamAshCharacterId Loser, int32 Variant = 0)
	{
		const int32 V = FMath::Clamp(Variant, 0, NumRoundWinVariants - 1);
		if(ViardicDialogue::Includes(Winner,Loser))return FString();
		if(Winner==EDreamAshCharacterId::Yuriho)return FString::Printf(TEXT("vo_yuriho_round_%d"),V);
		if(Loser==EDreamAshCharacterId::Yuriho)return FString();
		return FString::Printf(TEXT("vo_rwin_%s_vs_%s_v%d"), FighterKey(Winner), FighterKey(Loser), V);
	}

	inline FString MatchWinVoiceKey(EDreamAshCharacterId Winner, EDreamAshCharacterId Loser, int32 Variant = 0)
	{
		const int32 V = FMath::Clamp(Variant, 0, NumMatchWinVariants - 1);
		if(ViardicDialogue::Includes(Winner,Loser))return FString();
		if(Winner==EDreamAshCharacterId::Yuriho)return FString::Printf(TEXT("vo_yuriho_match_%d"),V==0?int(Loser):V+5);
		if(Loser==EDreamAshCharacterId::Yuriho)return FString();
		return FString::Printf(TEXT("vo_mwin_%s_vs_%s_v%d"), FighterKey(Winner), FighterKey(Loser), V);
	}

	inline const TCHAR* IntroChatLine(EDreamAshCharacterId P1, EDreamAshCharacterId P2, int32 Variant, int32 Turn)
	{
		if(ViardicDialogue::Includes(P1,P2))return ViardicDialogue::Opening(P1,P2,Variant,Turn);
		if(YurihoDialogue::Includes(P1,P2))return YurihoDialogue::Opening(P1,P2,Variant,Turn);
		static const TCHAR* Table[5][5][NumIntroVariants][2] = {
			// P1 = carmilla
			{
				{
					{ TEXT("Wait... stop touching your cheek like that. Who dared conjure my likeness?"), TEXT("Your likeness? Darling, I was just wondering which pathetic illusionist copied my face!") },
					{ TEXT("Hold on. Two thousand years of royal blood, and suddenly there are two of me?"), TEXT("Obviously one of us is a cheap shadow trick. And spoiler, sweetheart, it is not me.") },
					{ TEXT("Ludora... if this is one of your witch pranks, I swear I will burn your forest down."), TEXT("Oh, do not blame Ludora! Wait... why do you even know my threats word for word?!") },
					{ TEXT("Excuse me, why are you wearing my exact dress and twirling your hair like that?"), TEXT("Because it is my hair and my dress! Honestly, fighting myself is giving me a headache.") },
				},
				{
					{ TEXT("Still meddling, little monk? I will bleed your fragile humanity dry."), TEXT("You underestimate us, Carmilla. Your crimson empire ends before it begins.") },
					{ TEXT("Honestly, Reiju, do you ever get tired of chasing my shadow across the night?"), TEXT("Not while innocent blood is on your hands. Raise your guard.") },
					{ TEXT("Two thousand years I have waited to erase your kind, and a shaved little monk thinks he can stop me?"), TEXT("I uncovered your plan, and I trained my whole life for moments like this. You will not pass.") },
					{ TEXT("Oh, look at that grumpy little stance. Hands down low, pretending you are not terrified."), TEXT("My hands stay low so my strikes rise faster. Come see for yourself.") },
				},
				{
					{ TEXT("A monastery tin can? How quaint. Reiju sends scrap metal to die."), TEXT("Correction. Combat unit Mule is engineered specifically to terminate vampires.") },
					{ TEXT("Ugh, look at those clunky iron arms. Did your little monk build you out of temple bells?"), TEXT("Insults are irrelevant. Initiating high-priority vampire neutralization.") },
					{ TEXT("Stand aside, bucket of bolts. You do not even have blood worth spilling."), TEXT("Negative. Protective protocol prohibits yielding to Class-S vampire threats.") },
					{ TEXT("Really? Reiju programmed a servant machine to guard humanity? How tragically adorable."), TEXT("Master Reiju's programming is optimal. Prepare for mechanical restraint.") },
				},
				{
					{ TEXT("Careful, Ludora darling. Keep your hands to yourself until after we play."), TEXT("Mmm, no promises, Carmilla. You always look prettier when you get a little worked up.") },
					{ TEXT("You know we have a human world to conquer, right? Why are you swaying like that in front of me?"), TEXT("Relax, sweetie. Consider this a warm-up before we paint the city crimson together.") },
					{ TEXT("Honestly, Ludora, three hundred years old and you still flirt before every single spar."), TEXT("And two thousand years old, yet you still blush under all that poise. Come dance with me.") },
					{ TEXT("If one of your filthy little shadow puppets ruins my hair, you are buying me a castle."), TEXT("Deal. And if I win, you owe me a midnight drink alone, darling.") },
				},
				{
					{ TEXT("Another loud little prophet? Your prayers will taste sweet in the dark."), TEXT("Mock heaven all you want, Carmilla! God's light does not fear two thousand years of rot!") },
					{ TEXT("A church priest throwing karate stances at an immortal queen? Have humans truly lost their minds?"), TEXT("Faith guides the soul, vampire, and discipline sharpens the fist. Come taste both!") },
					{ TEXT("Reiju really dragged an old clergyman into his hopeless crusade? How deliciously desperate."), TEXT("Reiju does not stand alone! Humanity has a voice, and tonight it strikes back!") },
					{ TEXT("Put that little cross away, old man. Tonight belongs to the vampires."), TEXT("Not while I still breathe! I am a messenger of God, and your darkness breaks here!") },
				},
			},
			// P1 = reiju
			{
				{
					{ TEXT("I know your plan, Carmilla. You will not erase humanity while I draw breath."), TEXT("Bold words from a thirty-three-year-old mortal. Let me show you what two millennia feel like.") },
					{ TEXT("Stop playing with your hair and face me! Your slaughter ends tonight!"), TEXT("Oh, how rude. A true lady never rushes before breaking a stubborn little monk.") },
					{ TEXT("You think humanity is cattle for your vampire world. You could not be more wrong."), TEXT("Then entertain me, Reiju. Show me how hard cattle can fight back.") },
					{ TEXT("Every prayer bead on my wrist is a vow to end your reign, Carmilla."), TEXT("How charming. I will shatter every single one of them right across your face.") },
				},
				{
					{ TEXT("Hold on... am I looking into a mirror, or is this one of Ludora's shadow tricks?"), TEXT("I was just about to ask you the same thing! Wait... why do you have my exact prayer beads?!") },
					{ TEXT("Who are you? Why are you wearing the monastery sash and standing in my stance?"), TEXT("Because I am Reiju! Wait... if you are standing over there, then what is going on here?!") },
					{ TEXT("Careful. Carmilla's witches must have forged a double to break my focus."), TEXT("Funny, I was thinking the exact same thing about you. Guess only one way settles this!") },
					{ TEXT("Thirty-three years of training, and nobody warned me I would have to fight myself."), TEXT("Tell me about it. At least I know my own blind spots—so try to keep up!") },
				},
				{
					{ TEXT("Running live combat diagnostics, Mule. Do not hold back against me."), TEXT("Acknowledged, Master Reiju. Disabling safety limiters for monastery sparring.") },
					{ TEXT("Carmilla is faster than our last simulation, Mule. Let us test your reflexes."), TEXT("Updating intercept speed. Ready to demonstrate anti-vampire grapple protocols.") },
					{ TEXT("Keep your guard high and watch your footing, Mule. Show me what we built."), TEXT("Guard elevated. Hydraulic pressure nominal. Engaging Master Reiju.") },
					{ TEXT("If we are going to protect the monastery, both of us need to be sharper. Ready?"), TEXT("Always ready, Master Reiju. Commencing live durability test.") },
				},
				{
					{ TEXT("Save your tricks, witch. Your shadows cannot cloud a disciplined mind."), TEXT("Mmm, so serious, monk... Come on, let yourself look for just a second.") },
					{ TEXT("You serve Carmilla's madness, Ludora. Step aside before I break your puppets."), TEXT("Serve her? Oh honey, we are just close friends having a little dark fun.") },
					{ TEXT("That swaying dance will not distract me from your shadow attacks."), TEXT("Keep telling yourself that, darling. Most men crumble before my shadows even move.") },
					{ TEXT("Tell me where Carmilla is hiding, witch, and I will go easy on you."), TEXT("A girl never gives away her favorite vampire's secrets. Catch me first, handsome.") },
				},
				{
					{ TEXT("Good to spar beside you, Father David. Let us sharpen our resolve."), TEXT("My pleasure, Reiju! The church and the monastery stand united against the night!") },
					{ TEXT("I am glad you answered my call, Father. Carmilla's plan is worse than we feared."), TEXT("Then we waste no time! Test my karate against your monk discipline, friend!") },
					{ TEXT("Do not go easy on me just because you are a man of the cloth, David."), TEXT("Ha! A prophet who cannot throw a proper kick has no business hunting vampires!") },
					{ TEXT("Humanity is counting on both of us, Father. Show me your spirit."), TEXT("With God's guidance and clean footwork, we will push every shadow back!") },
				},
			},
			// P1 = mule
			{
				{
					{ TEXT("High-priority vampire detected. Executing termination directive."), TEXT("Ugh, Reiju's noisy little toaster again. I will tear your wires out.") },
					{ TEXT("Age analysis: two thousand years. Threat level: extreme. Engaging target Carmilla."), TEXT("Flattering scan, tin can, though a machine has no business quoting a lady's age.") },
					{ TEXT("Anti-vampire firmware loaded. Objective: prevent human extinction."), TEXT("You? Save humanity? Darling, you cannot even keep your joints from creaking.") },
					{ TEXT("Target arrogance levels exceeding sensors. Applying heavy iron correction."), TEXT("Oh, how cute—the monastery appliance has a sense of humor. Let us scrap it.") },
				},
				{
					{ TEXT("Master Reiju identified. Initiating monastery sparring protocol."), TEXT("Show me everything you learned, Mule. Treat me like a real threat.") },
					{ TEXT("Warning: Master Reiju's heart rate is elevated. Recommending intense combat drill."), TEXT("Good eye, Mule. Carmilla will not wait, so let us push your armor to the limit.") },
					{ TEXT("Servo calibration complete. Requesting permission to engage Master Reiju."), TEXT("Permission granted. Come at me with full strength!") },
					{ TEXT("Anti-vampire combat module ready for field validation, Master Reiju."), TEXT("Let us see if those iron hands can break my guard. Begin!") },
				},
				{
					{ TEXT("Error. Optical sensors detect identical chassis Unit Zero-One. Explain yourself."), TEXT("Negative. I am Unit Zero-One. Master Reiju did not authorize a second Mule.") },
					{ TEXT("Warning: mirror anomaly detected. Wait... why do you share my exact serial code?"), TEXT("Processing... Hypothesis: vampire illusion, or Master Reiju built a backup without telling me.") },
					{ TEXT("State your directive, duplicate machine. Why are we fighting each other?"), TEXT("Unknown. System conflict requires determining which Mule is the authentic guardian.") },
					{ TEXT("Halt. Your mechanical stance matches mine at ninety-nine point nine percent."), TEXT("Fascinating and deeply confusing. Initiating diagnostic duel to resolve identity error.") },
				},
				{
					{ TEXT("Vampire witch signature confirmed. Neutralizing shadow constructs."), TEXT("Ooh, slow down, big shiny toy... You haven't even watched me dance yet.") },
					{ TEXT("Warning: opponent hip sway is tactically inefficient. Analyzing hidden shadow vectors."), TEXT("Aw, you actually analyzed my sway? That is honestly kind of sweet, metal boy.") },
					{ TEXT("Seduction tactics have zero effect on monastery titanium plating."), TEXT("Really? Let us see if my shadows can find a soft spot under all that steel.") },
					{ TEXT("Target Ludora associated with primary threat Carmilla. Engaging containment."), TEXT("Leave Carmilla out of this, hunk of iron. Tonight you belong to me.") },
				},
				{
					{ TEXT("Allied clergyman detected. Running non-lethal combat calibration."), TEXT("Haha! Bring it on, Mule! Let's see how iron holds up against taekwondo!") },
					{ TEXT("Greetings, Priest David. Master Reiju asked me to test your defensive form."), TEXT("Bless Reiju for building such a loyal guardian! Strike true, iron brother!") },
					{ TEXT("Scanning martial arts database: karate and taekwondo confirmed. Raising guard."), TEXT("Sharp sensors! Now let us see if your circuits can read a prophet's kicks!") },
					{ TEXT("Holy energy readings detected. Adjusting sparring output for Priest David."), TEXT("No need to hold back, my mechanical friend! Iron sharpens iron!") },
				},
			},
			// P1 = ludora
			{
				{
					{ TEXT("Mmm, Carmilla sweetie... promise you will let me get close if I win?"), TEXT("Hmph. Keep your hands to yourself until you actually earn my attention, Ludora.") },
					{ TEXT("Don't look so tense, darling... a little dance with me will loosen you right up."), TEXT("Save the flirting for our prey, Ludora. Though I admit... you do amuse me.") },
					{ TEXT("You look stunning tonight, Carmilla. Almost makes me feel bad about messing up your hair."), TEXT("Touch a single strand of my hair, witch, and I will pin your shadows to the wall.") },
					{ TEXT("Come on, my favorite vampire queen... give me a quick dance before we conquer the world."), TEXT("Oh, very well. Just try to keep up with two thousand years of grace.") },
				},
				{
					{ TEXT("Aw, such a stiff little monk... Come watch me dance, darling."), TEXT("Your distractions mean nothing to me, Ludora. Keep your shadows back.") },
					{ TEXT("You work way too hard trying to stop Carmilla. Why not relax with me instead?"), TEXT("I will not rest while vampires threaten humanity. Prepare yourself.") },
					{ TEXT("Careful where you look, handsome... my shadows love a distracted fighter."), TEXT("My focus is unbroken, witch. Your dark magic ends here.") },
					{ TEXT("Three hundred years of dark magic, and you really want to fight me with bare hands?"), TEXT("Disciplined fists are more than enough to shatter your illusions.") },
				},
				{
					{ TEXT("Ooh, a big shiny toy! Let's see if my shadows can make you tremble."), TEXT("Negative. Titanium chassis does not tremble. Initiating anti-witch protocol.") },
					{ TEXT("Did that uptight monk really build you all by himself? You're kinda cute, metal boy."), TEXT("Compliment rejected. Focusing sensors on hostile shadow entities.") },
					{ TEXT("Relax those stiff shoulders, big guy... even a robot can enjoy a good sway."), TEXT("Shoulder actuators locked for combat. Proceeding to neutralize target Ludora.") },
					{ TEXT("All that heavy armor, and nobody taught you how to dance? Let me lead."), TEXT("Dance routines are not installed. Deploying heavy grapple countermeasures.") },
				},
				{
					{ TEXT("Whoa, wait a second... did one of my shadow spells backfire, or am I really that gorgeous?"), TEXT("Honestly? I'm not even mad. Though if you're me... wait, who is taking Carmilla out tonight?") },
					{ TEXT("Hold on, darling... why are you standing over there with my exact sway and my exact dress?"), TEXT("Wait, I thought you were one of my shadow puppets! Since when can my shadows talk back?!") },
					{ TEXT("Well hello, mirror image. Either I drank too much blood, or reality just doubled its best witch."), TEXT("Definitely weird... Still, I have to admit, we look incredible. Shall we dance?") },
					{ TEXT("Wait... if you are Ludora, and I am Ludora, why are we about to fight each other?"), TEXT("No idea, sweetie, but there is only room for one wicked beauty stealing the spotlight.") },
				},
				{
					{ TEXT("A handsome priest? Oh, you are going to be so fun to tempt."), TEXT("Temptation means nothing to a servant of God! Keep your dark tricks away, witch!") },
					{ TEXT("Don't clutch that cross so tight, Father... I promise my shadows don't bite hard."), TEXT("I have faced worse evils than a dancing witch! Prepare for righteous karate!") },
					{ TEXT("Mmm, a prophet who knows martial arts? Careful, Father, you might make me blush."), TEXT("Save your sweet talk for the darkness! Humanity's light will scatter your shadows!") },
					{ TEXT("Why help that gloomy monk when you could stay right here and watch me sway?"), TEXT("Because Reiju fights for every soul on this earth! Begone, foul enchantress!") },
				},
			},
			// P1 = david
			{
				{
					{ TEXT("Two millennia of sin ends here, Carmilla! Humanity will rise!"), TEXT("Preach all you like, little prophet. Nobody is coming to save your precious flock.") },
					{ TEXT("I have seen the dawn in my visions, vampire! Your dark empire will never come to pass!"), TEXT("How tedious. I will silence your prophecies and drown your church in crimson.") },
					{ TEXT("Reiju showed me your wicked scheme, Carmilla! God's messenger stands in your way!"), TEXT("A monk and a priest... truly, humanity is scraping the very bottom of the barrel.") },
					{ TEXT("My faith is my shield, and my karate is heaven's hammer! Face judgment, Carmilla!"), TEXT("Ugh, so loud and dramatic. Let me put you out of your misery cleanly.") },
				},
				{
					{ TEXT("Show me your strength, Reiju! Together we push back the night!"), TEXT("Gladly, Father David. Let our training forge an unbreakable defense.") },
					{ TEXT("The church stands behind your monastery, Reiju! Ready for a true test of martial arts?"), TEXT("Always, Father. Show me the full power of your karate and taekwondo.") },
					{ TEXT("Carmilla's shadow grows darker by the hour, Reiju. Let us make sure we are ready!"), TEXT("Agreed. Hold nothing back, David—every exchange makes us stronger.") },
					{ TEXT("I had a vision of humanity triumphing, Reiju—and your fists were right at the front!"), TEXT("Then let us turn that prophecy into reality. Come!") },
				},
				{
					{ TEXT("A blessed iron guardian! Test your steel against my karate, friend!"), TEXT("Affirmative, Priest David. Calculating optimal counter-strike angles.") },
					{ TEXT("Reiju crafted a noble sentinel for humanity! Show me what your gears can do, Mule!"), TEXT("Monastery defense systems online. Engaging Priest David in sparring mode.") },
					{ TEXT("Even forged steel can serve the light! Brace yourself for a taekwondo kick, Mule!"), TEXT("Impact bracing active. Ready to record Priest David's kick velocity.") },
					{ TEXT("A warrior of faith against a warrior of iron—what a glorious training match!"), TEXT("Sentiment noted. Maintaining strict mechanical combat posture.") },
				},
				{
					{ TEXT("Temptation means nothing to a servant of God! Begone, witch!"), TEXT("Oh lighten up, Father... you haven't even seen my best move yet.") },
					{ TEXT("Put your shadow puppets away, Ludora! Dark magic cannot triumph over faith!"), TEXT("Aww, don't be shy, Priest David. My shadows just want to get closer to you.") },
					{ TEXT("Three hundred years of wickedness ends beneath the dawn, enchantress!"), TEXT("Mmm, I love a man with passion... Let's see how long that discipline lasts.") },
					{ TEXT("You aid Carmilla in her war on mankind! I will strike your illusions down!"), TEXT("So dramatic! Come on, Father, let's dance before you start another sermon.") },
				},
				{
					{ TEXT("Heaven above... am I seeing a vision, or has the enemy worn my own face?"), TEXT("Steady, brother—I swear by the cross I am David! Wait... why do you sound just like me?!") },
					{ TEXT("Hold on! Which dark witch conjured a twin of God's own prophet?!"), TEXT("I was just about to ask you! Wait... can an illusion really know my exact karate stance?!") },
					{ TEXT("Lord give me strength... why am I standing across from myself right now?"), TEXT("Beats me, brother! Maybe this is a divine trial of faith—only one way to find out!") },
					{ TEXT("Wait a minute... same beard, same mantle, same cross... Am I dreaming?"), TEXT("If this is a dream, my taekwondo is about to wake us both right up!") },
				},
			},
		};
		return Table[FighterIndex(P1)][FighterIndex(P2)][FMath::Clamp(Variant, 0, NumIntroVariants - 1)][Turn == 0 ? 0 : 1];
	}

	inline const TCHAR* RoundWinLine(EDreamAshCharacterId Winner, EDreamAshCharacterId Loser, int32 Variant = 0)
	{
		if(ViardicDialogue::Includes(Winner,Loser))return ViardicDialogue::Finish(Winner,Loser,Variant,false);
		if(YurihoDialogue::Includes(Winner,Loser))return YurihoDialogue::Finish(Winner,Loser,Variant,false);
		static const TCHAR* Table[5][5][NumRoundWinVariants] = {
			// Winner = carmilla
			{
				{ TEXT("Pathetic copy. You cannot even mimic my grace."), TEXT("Honestly, fighting my own face is bizarre. Stay down for round two, imposter."), TEXT("One round proved who wears this crown better. Still... where did you even come from?") },
				{ TEXT("Hmph. One round down, monk, and you are already gasping."), TEXT("All that monastery training, and you still cannot touch my poise. Get up."), TEXT("Just one more round before I erase your little crusade forever, Reiju.") },
				{ TEXT("Dented already? Honestly, I expected better from Reiju's workshop."), TEXT("Look at those sparks flying. One more round and you are scrap metal."), TEXT("So slow and stiff! Get back up, tin can, I am not finished breaking you.") },
				{ TEXT("Naughty girl. Did you really think a little sway would distract me?"), TEXT("Oh Ludora, you will have to dance harder than that to take a round from me."), TEXT("One round to your queen, darling. Now stop teasing and show me real dark magic.") },
				{ TEXT("Where is your miracle now, priest? Get up for the next round."), TEXT("One round fallen, prophet. Let us see if your prayers hold up in the next."), TEXT("Cute karate kicks, old man, truly. Now stand up so I can break your spirit.") },
			},
			// Winner = reiju
			{
				{ TEXT("One round claimed. Your arrogance will cost you everything, Carmilla."), TEXT("Two thousand years made you careless. Stand up—we are not done yet."), TEXT("That was for humanity. One more round and your dark plan shatters.") },
				{ TEXT("Halfway there. Still no clue why I am fighting myself, though."), TEXT("Whoever forged my double forgot the heart behind my fists. Round two."), TEXT("Fighting my own reflection is unsettling... Stay sharp and finish this.") },
				{ TEXT("Good pressure, Mule, but your left guard is still open."), TEXT("Solid armor, friend. Adjust your timing and come again for round two."), TEXT("One round logged. Increase your speed next round—vampires move faster.") },
				{ TEXT("Your illusions are failing, witch. Stay focused."), TEXT("Shadows cannot strike what they cannot catch. Get ready for round two."), TEXT("One round down, Ludora. Your teasing will not save you in the next.") },
				{ TEXT("Sharp kicks, Father! Let us go another round!"), TEXT("Your karate kept me on my toes, David. Again!"), TEXT("One round to the monastery! Show me everything in round two, Father!") },
			},
			// Winner = mule
			{
				{ TEXT("Target armor compromised. Preparing round two suppression."), TEXT("Vampire evasion patterns logged. Efficiency increasing for next round."), TEXT("Round one victory confirmed. Master Reiju's anti-vampire code holds.") },
				{ TEXT("Round one complete. Updating strike telemetry, Master Reiju."), TEXT("Sparring round secured. Recommending higher guard angle, Master Reiju."), TEXT("Test phase one optimal. Ready for round two diagnostics.") },
				{ TEXT("Unit efficiency superior. Still unable to explain duplicate existence."), TEXT("Error persists: defeated myself in round one. Proceeding to second cycle."), TEXT("My actuators outperformed the copy. Rechecking serial registry before round two.") },
				{ TEXT("Shadow threat reduced. Recalibrating optical sensors."), TEXT("Witch distraction maneuver failed. Advancing to round two."), TEXT("Puppet signatures suppressed. Ready for next combat cycle.") },
				{ TEXT("Cleric martial arts logged. Increasing sparring output."), TEXT("Round one calibration complete. Priest David's strikes remain formidable."), TEXT("Chassis intact against taekwondo impact. Proceeding to round two.") },
			},
			// Winner = ludora
			{
				{ TEXT("Ooh, don't glare like that, Carmilla... You know you love it."), TEXT("One round for me, sweetie. Careful, or I really will collect my prize."), TEXT("Got you flustered, darling? Stand back up and dance with me again.") },
				{ TEXT("Still trying not to look, monk? My shadows aren't done yet."), TEXT("Aw, you're breathing so hard already, Reiju... Ready for round two?"), TEXT("One little dance and you tripped right into my shadows. Stand up, handsome.") },
				{ TEXT("Clumsy little machine... Care for another dance?"), TEXT("Ooh, did my shadows tangle up your gears, metal boy? Round two."), TEXT("One round down, shiny. Don't overheat before the fun really starts.") },
				{ TEXT("Nice try, honey, but my sway is way deadlier. Still super weird fighting myself."), TEXT("One round to the original! Wait... I am the original, right?"), TEXT("Okay, seeing myself hit the floor is weirdly funny. Get up, twin.") },
				{ TEXT("Oh Father, your heartbeat is racing... Ready for round two?"), TEXT("See? Even a righteous prophet gets tangled in my shadows. Get up, darling."), TEXT("One round won, Priest David. Let's see how long that composure holds.") },
			},
			// Winner = david
			{
				{ TEXT("Feel the weight of heaven's wrath! One round to the light!"), TEXT("Your arrogance cannot block righteous karate! Rise for round two, Carmilla!"), TEXT("One round down! Humanity's dawn draws closer with every strike!") },
				{ TEXT("Ha! Your fists are iron, Reiju! Again!"), TEXT("What a spirited round, brother! Let us go once more!"), TEXT("My taekwondo edged that one out—show me your counter in round two, Reiju!") },
				{ TEXT("Solid steel! Let's see how you handle round two, Mule!"), TEXT("My shins felt that armor! Wonderful sparring, iron friend!"), TEXT("One round to the church! Keep those mechanical guards up!") },
				{ TEXT("Your dark magic bends before faith! Stand up, witch!"), TEXT("Shadows scatter when the spirit stays pure! Ready for round two, Ludora!"), TEXT("One round claimed for the light! Your illusions will not prevail!") },
				{ TEXT("The spirit holds firm! Though truly, Lord, why are there two of me?!"), TEXT("One round won against my own reflection... What strange trial is this?"), TEXT("My twin knows every kick I know! Let us settle this mystery in round two!") },
			},
		};
		return Table[FighterIndex(Winner)][FighterIndex(Loser)][FMath::Clamp(Variant, 0, NumRoundWinVariants - 1)];
	}

	inline const TCHAR* MatchWinLine(EDreamAshCharacterId Winner, EDreamAshCharacterId Loser, int32 Variant = 0)
	{
		if(ViardicDialogue::Includes(Winner,Loser))return ViardicDialogue::Finish(Winner,Loser,Variant,true);
		if(YurihoDialogue::Includes(Winner,Loser))return YurihoDialogue::Finish(Winner,Loser,Variant,true);
		static const TCHAR* Table[5][5][NumMatchWinVariants] = {
			// Winner = carmilla
			{
				{ TEXT("Two thousand years cannot be duplicated. Kneel before the true queen."), TEXT("Whatever dark mirror spat you out, it is shattered now. There is only one Carmilla."), TEXT("Honestly, defeating myself was exhausting... at least my hair survived untouched.") },
				{ TEXT("Your precious monastery dies with you, Reiju. This world belongs to vampires now."), TEXT("All your training, all your vows—and you still fell at my boots. Humanity is finished."), TEXT("How satisfying to finally silence you, little monk. Now the crimson age truly begins.") },
				{ TEXT("Reduced to rust. Tell your little monk his toys cannot delay eternity."), TEXT("A pile of smoking scrap. Truly, humanity's last hope was pathetic."), TEXT("Sweep this broken machine out of my sight. The night belongs to me.") },
				{ TEXT("Flattering as always, Ludora. Come, we have a human world to conquer."), TEXT("Fun little dance, darling—now fetch our cloaks. The hunt awaits us."), TEXT("You fought wonderfully, Ludora, yet nobody outshines two thousand years of royalty.") },
				{ TEXT("Your prophecy is ashes, old man. Tonight, the crimson dawn begins."), TEXT("No miracle saved your church, Priest David. Mankind's era is over."), TEXT("Rest in the dark, prophet. Your god cannot reach you in my world.") },
			},
			// Winner = reiju
			{
				{ TEXT("It is finished, Carmilla. As long as I live, humanity will see tomorrow."), TEXT("Two thousand years of cruelty end tonight. The sun rises over your empire."), TEXT("You underestimated the human spirit, Carmilla. Your plan is dead.") },
				{ TEXT("Doubt conquered. Whatever mirror magic that was, my fists are ready for Carmilla."), TEXT("Even facing my own exact reflection, I refused to yield. Now back to the real fight."), TEXT("Fighting myself was the strangest test of my life... At least my stance held true.") },
				{ TEXT("Diagnostics complete, Mule. You are ready for the vampires."), TEXT("Excellent work today, Mule. With you guarding the monastery, humanity has hope."), TEXT("Power down and recharge, friend. Tonight we put your training to real use.") },
				{ TEXT("Your dark magic is broken, Ludora. Tell Carmilla I am coming for her."), TEXT("All the shadows in the woods cannot stop a focused monk. Stay down, witch."), TEXT("Your dance is over, Ludora. Humanity will not fall to your coven.") },
				{ TEXT("Thank you, Father David. With our strength united, the darkness has no chance."), TEXT("You honor the monastery with your martial arts, David. Let us save this world."), TEXT("Well sparred, Father. Together, we will push Carmilla back into the abyss.") },
			},
			// Winner = mule
			{
				{ TEXT("Primary vampire threat neutralized. Monastery defense objective fulfilled."), TEXT("Target Carmilla incapacitated. Humanity survival probability restored to maximum."), TEXT("Anti-vampire mission complete. Reporting total victory to Master Reiju.") },
				{ TEXT("Sparring concluded. Combat readiness at one hundred percent, Master Reiju."), TEXT("Simulation complete. Thank you for upgrading my combat protocols, Master Reiju."), TEXT("Victory logged against creator. Ready to deploy against vampire forces.") },
				{ TEXT("Duplicate decommissioned. Original unit remains operational—logging anomaly for Master Reiju."), TEXT("Identity conflict resolved. There is only one Mule in this monastery."), TEXT("Mirror chassis offline. Note to self: ask Master Reiju why there were two of me.") },
				{ TEXT("Witch threat terminated. Shadow constructs dissolved. Returning to monastery patrol."), TEXT("Target Ludora neutralized. Optical distraction countermeasures rated one hundred percent."), TEXT("Dark magic threat cleared. Resuming perimeter guard duty.") },
				{ TEXT("Calibration complete. Priest David's martial discipline exceeds projections."), TEXT("Sparring ended. Logging gratitude for Priest David's alliance with the monastery."), TEXT("Holy martial arts data archived. Together we will protect humanity, Father.") },
			},
			// Winner = ludora
			{
				{ TEXT("I win, Carmilla darling... Now you owe me a very long night of celebrating."), TEXT("Ooh, defeated my favorite vampire queen. Come here, sweetie, let me help you up."), TEXT("All mine for the evening, Carmilla. Don't pout—you look gorgeous when you lose.") },
				{ TEXT("Poor little monk... all that training, and my shadows still wrapped you up."), TEXT("See? Fighting me was pointless, Reiju. You should have just enjoyed the dance."), TEXT("Shhh... rest now, handsome. Carmilla and I have a whole world to remake.") },
				{ TEXT("All out of steam, metal boy? You were fun while you lasted."), TEXT("Aww, poor shiny robot all tangled in shadows. Tell Reiju to build a cuter one next time."), TEXT("No more marching around, tin man. My shadows always win the last dance.") },
				{ TEXT("Mirror shattered, darling. There is only room for one wicked beauty here."), TEXT("Still have no idea where my twin came from... though honestly, I looked amazing losing."), TEXT("Goodbye, copycat. Now I am off to tell Carmilla I just won a fight against myself.") },
				{ TEXT("Even a prophet falls when the dance gets too tempting. Sweet dreams, Father."), TEXT("All that karate and prayer, yet my shadows still stole your breath away."), TEXT("Don't feel bad, Priest David... three hundred years of charm is hard to resist.") },
			},
			// Winner = david
			{
				{ TEXT("By the grace of God, your reign of terror is broken! Humanity shall endure!"), TEXT("The dawn rises over your darkness, Carmilla! Mankind will never kneel to vampires!"), TEXT("Prophecy fulfilled! Faith and discipline have shattered your crimson empire!") },
				{ TEXT("Well fought, Reiju! Together we will drive every vampire from this land!"), TEXT("Your monk training is extraordinary, my friend! Now let us march against Carmilla!"), TEXT("Bless you, Reiju! With both our fists raised, evil stands no chance!") },
				{ TEXT("A true marvel of the monastery! Reiju built a noble weapon for the light!"), TEXT("What iron resolve, Mule! Humanity is blessed to have you on our side!"), TEXT("Glorious sparring, metal friend! May your gears never falter against the dark!") },
				{ TEXT("Your shadows scatter before the dawn, witch! Repent in the silence!"), TEXT("No dark enchantment can withstand the light of heaven and pure karate!"), TEXT("The dance of shadows is ended, Ludora! Humanity stands unafraid!") },
				{ TEXT("Faith proven through discipline. Though Lord, please never send another twin my way!"), TEXT("The strange mirror trial is over! Now let us focus on saving this world!"), TEXT("My reflection fought with righteous spirit—truly, heaven works in mysterious ways!") },
			},
		};
		return Table[FighterIndex(Winner)][FighterIndex(Loser)][FMath::Clamp(Variant, 0, NumMatchWinVariants - 1)];
	}
}
