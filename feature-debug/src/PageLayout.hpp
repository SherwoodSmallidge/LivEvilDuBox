#pragma once
#include "Performance.hpp"
namespace livevil {
struct PageFunction { unsigned page; Control control; const char* name; };
inline constexpr PageFunction pageFunctions[] = {
    {1,Control::InputVol,"Input"},{1,Control::InputMute,"Input Mute"},{1,Control::OutputVol,"Output"},{1,Control::OutputMute,"Output Mute"},
    {1,Control::Record,"REC"},{1,Control::Play,"PLAY"},{1,Control::Overdub,"OVERDUB"},{1,Control::Stop,"STOP"},{1,Control::Reverse,"REV"},
    {1,Control::DoubleLength,"2x Length"},{1,Control::Undo,"Undo"},{1,Control::Redo,"Redo"},{1,Control::Clear,"Clear Loop"},
    {1,Control::VinylForward,"Vinyl Scratch Fwd"},{1,Control::VinylBackward,"Vinyl Scratch Back"},{1,Control::ScratchWheel,"Scratch Wheel"},
    {2,Control::AutoMode,"AUTO / FREE"},{2,Control::SyncToMpc,"Sync to MPC"},{2,Control::PitchLock,"Pitch Lock"},
    {2,Control::ScratchLink,"Scratch Link"},{2,Control::LooperLink,"Looper Link"},{2,Control::FxLink,"FX Link"},
    {2,Control::Pad25,"25%"},{2,Control::Pad50,"50%"},{2,Control::Pad75,"75%"},{2,Control::Pad100,"100%"},
    {2,Control::KeepFirst,"Keep 1st"},{2,Control::KeepSecond,"Keep 2nd"},{2,Control::HalfTime,"Half Time"},{2,Control::NormalTime,"Normal"},{2,Control::DoubleTime,"Double Time"},
    {3,Control::Echo,"Echo"},{3,Control::EchoTime,"Echo Timing"},{3,Control::EchoTone,"Echo Tone"},{3,Control::EchoMix,"Echo Mix"},{3,Control::EchoFeedback,"Echo Feedback"},
    {3,Control::ReverseEcho,"Reverse Echo"},{3,Control::ReverseTime,"Reverse Timing"},{3,Control::ReverseTone,"Reverse Tone"},{3,Control::ReverseMix,"Reverse Mix"},{3,Control::ReverseFeedback,"Reverse Feedback"},
    {3,Control::Verb,"Verb"},{3,Control::VerbTone,"Verb Tone"},{3,Control::VerbDecay,"Verb Decay"},{3,Control::VerbMix,"Verb Mix"},{3,Control::VerbPan,"Verb Pan"},
    {4,Control::Phaser,"Phaser"},{4,Control::PhaseTime,"Phase Timing"},{4,Control::PhaseRes,"Phase Res"},{4,Control::PhaseMix,"Phase Mix"},{4,Control::PhasePan,"Phase Pan"},
    {4,Control::Trem,"Tremolo"},{4,Control::TremTime,"Trem Rate"},{4,Control::TremWaveShape,"Wave Shape"},{4,Control::TremMix,"Trem Mix"},{4,Control::TremPan,"Trem Pan"},
    {4,Control::Chorus,"Chorus/Flange"},{4,Control::ChorusTime,"Chorus Time"},{4,Control::ChorusRes,"Chorus Res"},{4,Control::ChorusMix,"Chorus Mix"},{4,Control::ChorusPan,"Chorus Pan"},
    {5,Control::HPFEnable,"HPF On"},{5,Control::HPF,"HPF"},{5,Control::HPFRes,"HPF Res"},{5,Control::LPFEnable,"LPF On"},{5,Control::LPF,"LPF"},{5,Control::LPFRes,"LPF Res"},
    {5,Control::PitchEnable,"Pitch On"},{5,Control::Pitch,"Pitch Drop"},{5,Control::Pitch2,"-2 st"},{5,Control::Pitch5,"-5 st"},{5,Control::Pitch7,"-7 st"},
    {5,Control::Tube,"Tube/Bit"},{5,Control::TubeGain,"Tube Gain"},{5,Control::TubeBit,"Bit"},{5,Control::TubeTone,"Tube Tone"},{5,Control::TubePan,"Tube Pan"},
    {5,Control::Random,"RND"},{5,Control::Set1,"SET 1"},{5,Control::Set2,"SET 2"},{5,Control::UnlatchAll,"UNLATCH ALL"},
    {6,Control::InputVol,"Input"},{6,Control::RecVol,"Record"},{6,Control::LoopVol,"Loop Vol"},{6,Control::LoopPan,"Loop Pan"},{6,Control::OutputVol,"Output"},
    {6,Control::InputMute,"Input Mute"},{6,Control::RecMute,"Rec Mute"},{6,Control::LoopMute,"Loop Mute"},{6,Control::OutputMute,"Output Mute"},
    {6,Control::Tempo,"Tempo"},{6,Control::Monitor,"Monitor"},{6,Control::AutoPan,"Auto Pan"},{6,Control::Pre,"FX Pre"},{6,Control::TempoFollow,"Follow MPC BPM"}
};
inline constexpr unsigned pageFunctionCount=sizeof(pageFunctions)/sizeof(pageFunctions[0]);
}
