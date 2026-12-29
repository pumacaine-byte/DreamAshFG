#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

namespace AshAudio
{
	inline float& MasterGain() { static float V = 1.f; return V; }
	inline float& SfxGain()    { static float V = 1.f; return V; }
	inline float& VoiceGain()  { static float V = 1.f; return V; }

	inline void SetVolumes(int32 MasterPct, int32 SfxPct, int32 VoicePct)
	{
		MasterGain() = FMath::Clamp(MasterPct, 0, 100) / 100.f;
		SfxGain()    = FMath::Clamp(SfxPct,    0, 100) / 100.f;
		VoiceGain()  = FMath::Clamp(VoicePct,  0, 100) / 100.f;
	}

	inline TMap<FString, TArray<uint8>>& PcmBank()
	{
		static TMap<FString, TArray<uint8>> Bank;
		return Bank;
	}

	inline TArray<TWeakObjectPtr<UAudioComponent>>& ActiveVoices()
	{
		static TArray<TWeakObjectPtr<UAudioComponent>> Voices;
		return Voices;
	}

	inline TWeakObjectPtr<UAudioComponent>(&FighterVoiceSlots())[2]
	{
		static TWeakObjectPtr<UAudioComponent> Slots[2];
		return Slots;
	}

	inline const TArray<uint8>& LoadPcm(const TCHAR* Key)
	{
		static const TArray<uint8> Empty;
		if (!Key || !*Key) return Empty;
		auto& PCM = PcmBank().FindOrAdd(Key);
		if (!PCM.Num())
		{
			FFileHelper::LoadFileToArray(PCM, *(FPaths::ProjectDir() / TEXT("ArtPipeline/sound") / (FString(Key) + TEXT(".pcm"))));
		}
		return PCM;
	}

	/** Returns the duration in seconds of a 48 kHz mono int16 .pcm clip (0 if missing). */
	inline float GetDurationSeconds(const TCHAR* Key)
	{
		const auto& PCM = LoadPcm(Key);
		return PCM.Num() > 0 ? (float(PCM.Num()) / 96000.f) : 0.f;
	}

	/** Stops any currently playing vo_* announcer or fighter voice clips. */
	inline void StopVoices()
	{
		auto& Voices = ActiveVoices();
		for (int32 i = Voices.Num() - 1; i >= 0; --i)
		{
			if (UAudioComponent* Comp = Voices[i].Get())
			{
				if (IsValid(Comp))
				{
					Comp->Stop();
				}
			}
		}
		Voices.Reset();
		auto& Slots = FighterVoiceSlots();
		for (int32 s = 0; s < 2; ++s)
		{
			if (UAudioComponent* Comp = Slots[s].Get())
			{
				if (IsValid(Comp))
				{
					Comp->Stop();
				}
			}
			Slots[s].Reset();
		}
	}

	/** Per-character voice volume gain (raises all Mule voices by +30% to match cast loudness cleanly). */
	inline float VoiceRoleGain(const TCHAR* Key)
	{
		if (!Key || !*Key) return 1.f;
		const FString K(Key);
		const bool bIsMuleVoice =
			K.StartsWith(TEXT("vo_super_mule_"))
			|| K.StartsWith(TEXT("vo_atk_mule_"))
			|| K.StartsWith(TEXT("vo_hurt_mule_"))
			|| K.StartsWith(TEXT("vo_ko_mule_"))
			|| K.StartsWith(TEXT("vo_rwin_mule_"))
			|| K.StartsWith(TEXT("vo_mwin_mule_"))
			|| (K.StartsWith(TEXT("vo_chat_mule_vs_")) && K.EndsWith(TEXT("_a")))
			|| (K.StartsWith(TEXT("vo_chat_")) && K.Contains(TEXT("_vs_mule_")) && K.EndsWith(TEXT("_b")));
		return bIsMuleVoice ? 1.30f : 1.f;
	}

	inline void Play(UObject* Context, const TCHAR* Key, float Gain = 0.65f, float Pitch = 1.f)
	{
		if (!Context || !Context->GetWorld() || !Context->GetWorld()->HasBegunPlay() || !FApp::CanEverRenderAudio()) return;
		const bool bIsVoice = Key && FCString::Strnicmp(Key, TEXT("vo_"), 3) == 0;
		const float ScaledGain = Gain * MasterGain() * (bIsVoice ? (VoiceGain() * VoiceRoleGain(Key)) : SfxGain());
		if (ScaledGain <= 0.001f) return;
		const auto& PCM = LoadPcm(Key);
		if (!PCM.Num()) return;
		auto* Wave = NewObject<USoundWaveProcedural>();
		Wave->NumChannels = 1;
		Wave->SetSampleRate(48000);
		Wave->Duration = PCM.Num() / 96000.f;
		Wave->bLooping = false;
		Wave->QueueAudio(PCM.GetData(), PCM.Num());
		if (auto* Sound = UGameplayStatics::SpawnSound2D(Context, Wave, ScaledGain, Pitch))
		{
			if (bIsVoice)
			{
				auto& Voices = ActiveVoices();
				Voices.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& W) { return !W.IsValid(); });
				Voices.Add(Sound);
			}
			FTimerHandle Handle;
			Context->GetWorld()->GetTimerManager().SetTimer(Handle, Sound, &UAudioComponent::Stop, Wave->Duration / Pitch + 0.05f, false);
		}
	}

	/** Plays a fighter vocal line on a dedicated per-fighter channel so combat barks never overlap or clip Supers/KOs. */
	inline void PlayFighterVoice(UObject* Context, int32 PlayerIndex, const TCHAR* Key, float Gain = 0.90f, bool bInterruptCurrent = true, float Pitch = 1.f)
	{
		if (!Context || !Context->GetWorld() || !Context->GetWorld()->HasBegunPlay() || !FApp::CanEverRenderAudio()) return;
		const float ScaledGain = Gain * MasterGain() * VoiceGain() * VoiceRoleGain(Key);
		if (ScaledGain <= 0.001f) return;
		const int32 SlotIdx = (PlayerIndex == 1) ? 1 : 0;
		auto& Slot = FighterVoiceSlots()[SlotIdx];
		if (UAudioComponent* Existing = Slot.Get())
		{
			if (IsValid(Existing) && Existing->IsPlaying())
			{
				if (!bInterruptCurrent) return;
				Existing->Stop();
			}
		}
		const auto& PCM = LoadPcm(Key);
		if (!PCM.Num()) return;
		auto* Wave = NewObject<USoundWaveProcedural>();
		Wave->NumChannels = 1;
		Wave->SetSampleRate(48000);
		Wave->Duration = PCM.Num() / 96000.f;
		Wave->bLooping = false;
		Wave->QueueAudio(PCM.GetData(), PCM.Num());
		if (auto* Sound = UGameplayStatics::SpawnSound2D(Context, Wave, ScaledGain, Pitch))
		{
			Slot = Sound;
			auto& Voices = ActiveVoices();
			Voices.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& W) { return !W.IsValid(); });
			Voices.Add(Sound);
			FTimerHandle Handle;
			Context->GetWorld()->GetTimerManager().SetTimer(Handle, Sound, &UAudioComponent::Stop, Wave->Duration / Pitch + 0.05f, false);
		}
	}

	// ============================================================================================
	//  Stereo 48 kHz Streaming Music Engine (40% default in-game music volume)
	// ============================================================================================
	inline constexpr float DefaultMusicVolume = 0.40f;
	inline constexpr int32 MusicBytesPerSec = 48000 * 2 * 2; // 48 kHz * 2 channels * 2 bytes (int16)

	struct FMusicState
	{
		TArray<uint8> PcmData;
		FString Key;
		int64 ByteCursor = 0;
		bool bLooping = false;
		bool bActive = false;
		float BaseGain = DefaultMusicVolume;
		double DurationSec = 0.0;
		double ElapsedSec = 0.0;
		TWeakObjectPtr<USoundWaveProcedural> Wave;
		TWeakObjectPtr<UAudioComponent> Comp;
	};

	inline FMusicState& MusicState()
	{
		static FMusicState State;
		return State;
	}

	inline FString MusicFilePath(const TCHAR* Key)
	{
		return FPaths::ProjectDir() / TEXT("ArtPipeline/music") / (FString(Key) + TEXT(".pcm"));
	}

	/** Returns duration in seconds of a 48 kHz stereo int16 .pcm track on disk (0 if missing). */
	inline double GetMusicDurationSeconds(const TCHAR* Key)
	{
		if (!Key || !*Key) return 0.0;
		const int64 SizeBytes = IFileManager::Get().FileSize(*MusicFilePath(Key));
		return SizeBytes > 0 ? (double(SizeBytes) / double(MusicBytesPerSec)) : 0.0;
	}

	inline FString CurrentMusicKey()  { return MusicState().bActive ? MusicState().Key : FString(); }
	inline bool IsMusicActive()       { return MusicState().bActive; }
	inline bool IsMusicLooping()      { return MusicState().bActive && MusicState().bLooping; }
	inline float CurrentMusicGain()   { return MusicState().bActive ? (MusicState().BaseGain * MasterGain()) : 0.f; }

	inline void StopMusic()
	{
		FMusicState& M = MusicState();
		if (UAudioComponent* C = M.Comp.Get())
		{
			if (IsValid(C))
			{
				C->Stop();
			}
		}
		M.Comp.Reset();
		M.Wave.Reset();
		M.PcmData.Empty();
		M.Key.Empty();
		M.ByteCursor = 0;
		M.bLooping = false;
		M.bActive = false;
		M.DurationSec = 0.0;
		M.ElapsedSec = 0.0;
	}

	inline void FeedMusicBuffer(FMusicState& M, int32 TargetQueuedBytes)
	{
		USoundWaveProcedural* Wave = M.Wave.Get();
		if (!Wave || !IsValid(Wave) || M.PcmData.Num() < 4) return;
		const int64 TotalBytes = M.PcmData.Num();
		while (Wave->GetAvailableAudioByteCount() < TargetQueuedBytes)
		{
			int64 Remaining = TotalBytes - M.ByteCursor;
			if (Remaining <= 0)
			{
				if (!M.bLooping) break;
				M.ByteCursor = 0;
				Remaining = TotalBytes;
			}
			const int32 Chunk = static_cast<int32>(FMath::Min<int64>(Remaining, MusicBytesPerSec / 2)); // 0.5s chunks
			if (Chunk <= 0) break;
			Wave->QueueAudio(M.PcmData.GetData() + M.ByteCursor, Chunk);
			M.ByteCursor += Chunk;
		}
	}

	/** Starts a 48 kHz stereo music track from ArtPipeline/music/<Key>.pcm at BaseGain (default 40%). */
	inline bool PlayMusic(UObject* Context, const TCHAR* Key, float BaseGain = DefaultMusicVolume, bool bLoop = true)
	{
		StopMusic();
		if (!Key || !*Key) return false;

		FMusicState& M = MusicState();
		if (!FFileHelper::LoadFileToArray(M.PcmData, *MusicFilePath(Key)) || M.PcmData.Num() < 4)
		{
			M.PcmData.Empty();
			return false;
		}
		// Ensure exact 4-byte stereo int16 frame alignment
		const int32 Aligned = M.PcmData.Num() & ~3;
		if (Aligned != M.PcmData.Num()) M.PcmData.SetNum(Aligned, EAllowShrinking::No);

		M.Key = Key;
		M.BaseGain = FMath::Clamp(BaseGain, 0.f, 1.f);
		M.bLooping = bLoop;
		M.bActive = true;
		M.ByteCursor = 0;
		M.DurationSec = double(M.PcmData.Num()) / double(MusicBytesPerSec);
		M.ElapsedSec = 0.0;

		if (Context && Context->GetWorld() && Context->GetWorld()->HasBegunPlay() && FApp::CanEverRenderAudio())
		{
			USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(Context);
			Wave->NumChannels = 2;
			Wave->SetSampleRate(48000);
			Wave->Duration = INDEFINITELY_LOOPING_DURATION;
			Wave->bLooping = false;
			M.Wave = Wave;
			FeedMusicBuffer(M, MusicBytesPerSec * 2); // Pre-buffer 2.0s cleanly

			const float Vol = FMath::Max(0.0001f, M.BaseGain * MasterGain());
			if (UAudioComponent* Comp = UGameplayStatics::SpawnSound2D(Context, Wave, Vol, 1.f))
			{
				Comp->bAutoDestroy = false;
				Comp->bIsUISound = true;
				M.Comp = Comp;
			}
		}
		return true;
	}

	/** Advances streaming music feed & returns true on the tick a non-looping track finishes. */
	inline bool TickMusic(float DeltaSeconds)
	{
		FMusicState& M = MusicState();
		if (!M.bActive) return false;

		M.ElapsedSec += double(FMath::Max(0.f, DeltaSeconds));

		if (UAudioComponent* Comp = M.Comp.Get())
		{
			if (IsValid(Comp))
			{
				Comp->SetVolumeMultiplier(FMath::Max(0.0001f, M.BaseGain * MasterGain()));
			}
		}

		if (USoundWaveProcedural* Wave = M.Wave.Get())
		{
			if (IsValid(Wave))
			{
				FeedMusicBuffer(M, MusicBytesPerSec * 2);
				if (!M.bLooping)
				{
					const bool bBufferDrained = (M.ByteCursor >= M.PcmData.Num() && Wave->GetAvailableAudioByteCount() == 0);
					if (bBufferDrained || M.ElapsedSec >= M.DurationSec + 0.15)
					{
						StopMusic();
						return true;
					}
				}
				return false;
			}
		}

		// Headless / -NoSound deterministic timing path
		if (M.bLooping)
		{
			if (M.DurationSec > 0.0 && M.ElapsedSec >= M.DurationSec)
			{
				M.ElapsedSec = FMath::Fmod(M.ElapsedSec, M.DurationSec);
			}
			return false;
		}
		if (M.ElapsedSec >= M.DurationSec)
		{
			StopMusic();
			return true;
		}
		return false;
	}
}
