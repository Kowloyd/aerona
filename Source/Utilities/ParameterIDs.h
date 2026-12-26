#pragma once
// Every automatable parameter in one place. The token doubles as the stable host ID:
// never rename or reuse a token once released - only append.
#include "DSPUtilities.h"

#define AERONA_SRC   "None|LFO 1|LFO 2|Envelope 1|Envelope 2|Velocity|Aftertouch|Mod Wheel|Bellows Pressure|Bellows Flow|Expression|Breath|Sequencer|Random|Key Track|Chaos X|Chaos Y"
#define AERONA_DST   "None|Reed Character|Harmonic Richness|Detune|Air Pressure|Airflow|Air Noise|Grain Density|Grain Size|Grain Position|Spectral Motion|Frequency Shift|Morph Position|Filter Cutoff|Filter Resonance|Saturation Drive|Chorus Mix|Delay Mix|Delay Feedback|Reverb Mix|Stereo Width|Pitch|Odd/Even|Reed Level|Air Level|Morph Level|Bellows Shake|Bellows Vibrato|Bellows Pulse|Beating|Mechanical Level|Unpitched Air|Reed Instability|Rift Mix|Breed|Bones|Fold|Ring|Repeater Chance|Swarm|Evolve|Machine|Fuzz|Worn Tape|Saw Level|Half Key|Overtone Sweep|Overtone Amount|Body Size"
#define AERONA_CCD   "Off|Bellows Pressure|Bellows Flow|Bellows Flutter|Master Level|Morph Position|Filter Cutoff|Reverb Mix|Bellows Shake|Bellows Vibrato|Subito Piano|Mechanical Level"
#define AERONA_DIV   "4/1|2/1|1/1|1/2|1/2T|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32"
#define AERONA_WAVE  "Sine|Triangle|Saw|Reverse Saw|Square|Random|Sample & Hold"
#define AERONA_OUT   "Master FX|Direct|Aux Bus"
#define AERONA_FOOT  "32'|16'|8'|5 1/3'|4'|2 2/3'|2'|1 3/5'|Inharm A|Inharm B"
#define AERONA_REGS  "Bassoon 16'|Clarinet 8'|Piccolo 4'|Musette 8'+8'|Master 16'+8'+4'|Double Octave|Tremolo|Experimental"

#define AERONA_ARTIC "As Played|Legato|Staccato|Portato|Tenuto|Marcato|Accent|Sforzando|Non Legato|Phrase Legato"
#define AERONA_SCALES "Equal|Just|Pythagorean|Meantone 1/4|Werckmeister III|Quarter-tone|Rast|Bayati|Slendro|Pelog|Harmonic Series"
#define AERONA_KEYS  "C|C#|D|Eb|E|F|F#|G|Ab|A|Bb|B"

// F(id, name, min, max, default, mid (0 = linear), unit, group)   B(id, name, default, group)
// C(id, name, choices, default, group)                            I(id, name, min, max, default, group)
#define AERONA_PARAMS(F, B, C, I) \
 C(routing,"Routing","Serial|Parallel|Hybrid|Independent",0,Global) \
 F(hybReedAir,"Reed > Air",0,1,.5f,0,"",Global) F(hybReedMorph,"Reed > Morph",0,1,.5f,0,"",Global) F(hybAirMorph,"Air > Morph",0,1,.5f,0,"",Global) \
 B(reedOn,"Reed",1,Global) F(reedVol,"Reed Volume",-60,6,0,-12,"dB",Global) F(reedPan,"Reed Pan",-1,1,0,0,"",Global) F(reedMix,"Reed Mix",0,1,1,0,"",Global) F(reedSend,"Reed Send",0,1,0,0,"",Global) C(reedOut,"Reed Output",AERONA_OUT,0,Global) \
 B(airOn,"Air",1,Global) F(airVol,"Air Volume",-60,6,0,-12,"dB",Global) F(airPan,"Air Pan",-1,1,0,0,"",Global) F(airMix,"Air Mix",0,1,1,0,"",Global) F(airSend,"Air Send",0,1,0,0,"",Global) C(airOut,"Air Output",AERONA_OUT,0,Global) \
 B(morphOn,"Morph",0,Global) F(morphVol,"Morph Volume",-60,6,0,-12,"dB",Global) F(morphPan,"Morph Pan",-1,1,0,0,"",Global) F(morphMix,"Morph Mix",0,1,1,0,"",Global) F(morphSend,"Morph Send",0,1,0,0,"",Global) C(morphOut,"Morph Output",AERONA_OUT,0,Global) \
 F(masterGain,"Master",-60,12,0,-6,"dB",Global) F(patchTrim,"Patch Level",-24,24,0,0,"dB",Global) C(quality,"Quality","Eco|Normal|High",1,Global) \
 C(voiceMode,"Voice Mode","Poly|Mono|Unison",0,Voice) I(maxVoices,"Voices",1,16,16,Voice) C(priority,"Priority","Last|Lowest|Highest",0,Voice) I(uniVoices,"Unison Voices",2,8,4,Voice) F(uniDetune,"Unison Detune",0,60,12,0,"ct",Voice) F(uniSpread,"Unison Spread",0,1,.7f,0,"",Voice) \
 C(glideMode,"Glide Mode","Off|Legato|Portamento",0,Voice) F(glideTime,"Glide Time",.005f,3,.08f,.25f,"s",Voice) F(velSens,"Velocity Sens",0,1,.35f,0,"",Voice) I(bendRange,"Bend Range",0,24,2,Voice) F(tune,"Fine Tune",-100,100,0,0,"ct",Voice) I(transpose,"Transpose",-24,24,0,Voice) \
 C(reg,"Register",AERONA_REGS,3,Reed) \
 F(rdRich,"Richness",0,1,.55f,0,"",Reed) F(rdBalance,"Balance",-1,1,0,0,"",Reed) F(rdOddEven,"Odd / Even",-1,1,0,0,"",Reed) F(rdUpper,"Upper Partials",0,1,.6f,0,"",Reed) F(rdTilt,"Spectral Tilt",-1,1,-.1f,0,"",Reed) F(rdHarmInst,"Harm. Instability",0,1,.1f,0,"",Reed) \
 F(rdCoupling,"Coupling",0,1,.15f,0,"",Reed) F(rdCoupFreq,"Coupling Freq",.1f,30,2,4,"Hz",Reed) F(rdDetune,"Detuning",0,60,0,15,"ct",Reed) F(rdPhase,"Phase Relation",0,1,.25f,0,"",Reed) F(rdInteract,"Interaction",0,1,.15f,0,"",Reed) \
 F(rdMech,"Mechanical Inst.",0,1,.15f,0,"",Reed) F(rdAge,"Reed Aging",0,1,.15f,0,"",Reed) F(rdMetal,"Metallic",0,1,.2f,0,"",Reed) F(rdPitchVar,"Pitch Variation",0,1,.12f,0,"",Reed) F(rdAttIrr,"Attack Irregular.",0,1,.2f,0,"",Reed) F(rdRelease,"Reed Release",.005f,2,.06f,.25f,"s",Reed) F(rdSpread,"Reed Spread",0,1,.5f,0,"",Reed) \
 F(apAmount,"Pressure",0,1.5f,1,0,"",Air) F(apResponse,"Response",0,1,.75f,0,"",Air) F(apCurve,"Curve",-1,1,0,0,"",Air) F(apSens,"Sensitivity",0,1,.4f,0,"",Air) F(apInst,"Instability",0,1,.1f,0,"",Air) \
 F(afSpeed,"Flow Speed",.1f,20,3,4,"Hz",Air) F(afIntens,"Flow Intensity",0,1,.5f,0,"",Air) F(afResp,"Flow Response",0,1,.6f,0,"",Air) F(afMod,"Flow Modulation",0,1,0,0,"",Air) F(afTurb,"Turbulence",0,1,.2f,0,"",Air) \
 F(anLevel,"Noise Level",0,1,.18f,0,"",Air) F(anColor,"Noise Color",0,1,.5f,0,"",Air) F(anDens,"Noise Density",0,1,1,0,"",Air) F(anMod,"Noise Modulation",0,1,.4f,0,"",Air) F(anReso,"Noise Resonance",0,1,.15f,0,"",Air) \
 F(arFreq,"Resonance Freq",80,6000,620,700,"Hz",Air) F(arAmount,"Resonance",0,1,.3f,0,"",Air) F(arWidth,"Width",0,1,.5f,0,"",Air) F(arChar,"Character",0,1,.3f,0,"",Air) \
 C(blMode,"Bellows Mode","Manual|MIDI|Automatic",0,Bellows) F(blPressure,"Bellows Pressure",0,1,.75f,0,"",Bellows) F(blFlow,"Bellows Flow",0,1,.5f,0,"",Bellows) F(blInertia,"Inertia",0,1,.35f,0,"",Bellows) F(blFlutter,"Flutter",0,1,0,0,"",Bellows) F(blNoise,"Bellows Noise",0,1,.05f,0,"",Bellows) F(blInst,"Bellows Instab.",0,1,.1f,0,"",Bellows) F(blResponse,"Bellows Response",-1,1,0,0,"",Bellows) \
 C(blDir,"Direction","Push|Pull|Alternate",2,Bellows) C(blCurve,"Movement","Breath|Push-Pull|Swell|Bellow Shake|Sforzando|Crescendo|Diminuendo|Oscillation",0,Bellows) F(blRate,"Move Rate",.02f,8,.25f,.6f,"Hz",Bellows) F(blDepth,"Move Depth",0,1,.6f,0,"",Bellows) F(blLfo,"LFO 1 Amount",-1,1,0,0,"",Bellows) \
 I(cc1num,"CC A Number",0,127,2,Midi) C(cc1dst,"CC A Target",AERONA_CCD,1,Midi) F(cc1amt,"CC A Amount",0,1,1,0,"",Midi) I(cc2num,"CC B Number",0,127,11,Midi) C(cc2dst,"CC B Target",AERONA_CCD,1,Midi) F(cc2amt,"CC B Amount",0,1,1,0,"",Midi) \
 I(cc3num,"CC C Number",0,127,1,Midi) C(cc3dst,"CC C Target",AERONA_CCD,3,Midi) F(cc3amt,"CC C Amount",0,1,.5f,0,"",Midi) I(cc4num,"CC D Number",0,127,74,Midi) C(cc4dst,"CC D Target",AERONA_CCD,6,Midi) F(cc4amt,"CC D Amount",0,1,1,0,"",Midi) \
 C(moSource,"Morph Source","Procedural|Reed|Air|Reed + Air|All Engines|External Input",4,Morph) \
 B(grOn,"Granular",1,Morph) F(grSize,"Grain Size",5,600,90,80,"ms",Morph) F(grDens,"Grain Density",1,150,28,25,"/s",Morph) F(grPos,"Grain Position",0,1,.15f,0,"",Morph) F(grScat,"Grain Scatter",0,1,.25f,0,"",Morph) F(grPitch,"Grain Pitch",-24,24,0,0,"st",Morph) F(grRand,"Pitch Random",0,12,0,3,"st",Morph) F(grFeed,"Grain Feedback",0,.95f,.2f,0,"",Morph) C(grWin,"Grain Window","Hann|Triangle|Tukey|Percussive|Reverse",0,Morph) F(grSpread,"Grain Spread",0,1,.6f,0,"",Morph) \
 B(spOn,"Spectral",0,Morph) B(spFreeze,"Freeze",0,Morph) F(spShift,"Harmonic Shift",-24,24,0,0,"st",Morph) F(spBlur,"Spectral Blur",0,1,.2f,0,"",Morph) F(spMotion,"Spectral Motion",0,1,.2f,0,"",Morph) F(spReso,"Partial Reson.",0,1,.2f,0,"",Morph) F(spDens,"Spectral Density",0,1,1,0,"",Morph) F(spFreq,"Frequency Shift",-1000,1000,0,0,"Hz",Morph) \
 F(pgMetal,"Metallic Osc",0,1,.5f,0,"",Morph) F(pgIrreg,"Irregular Harm.",0,1,.2f,0,"",Morph) F(pgReso,"Mod. Resonance",0,1,0,0,"",Morph) F(pgOrganic,"Organic Noise",0,1,0,0,"",Morph) F(pgReed,"Synthetic Reed",0,1,0,0,"",Morph) F(pgNonlin,"Nonlinear Gen",0,1,0,0,"",Morph) F(pgChar,"Gen Character",0,1,.4f,0,"",Morph) F(pgMotion,"Gen Motion",0,1,.3f,0,"",Morph) \
 C(moA,"Morph A","Input|Procedural|Granular|Spectral",1,Morph) C(moB,"Morph B","Input|Procedural|Granular|Spectral",2,Morph) F(moPos,"Morph Position",0,1,.5f,0,"",Morph) F(moRate,"Morph Rate",.02f,10,.2f,.7f,"Hz",Morph) F(moCurve,"Morph Curve",-1,1,0,0,"",Morph) F(moDepth,"Morph Depth",0,1,0,0,"",Morph) F(moRand,"Morph Random",0,1,0,0,"",Morph) C(moModSrc,"Morph Mod Src",AERONA_SRC,0,Morph) F(moMod,"Morph Modulation",-1,1,0,0,"",Morph) \
 C(lf1Wave,"LFO 1 Wave",AERONA_WAVE,0,Mod) F(lf1Rate,"LFO 1 Rate",.02f,20,2,2,"Hz",Mod) B(lf1Sync,"LFO 1 Sync",0,Mod) C(lf1Div,"LFO 1 Division",AERONA_DIV,6,Mod) F(lf1Depth,"LFO 1 Depth",0,1,1,0,"",Mod) F(lf1Phase,"LFO 1 Phase",0,1,0,0,"",Mod) \
 C(lf2Wave,"LFO 2 Wave",AERONA_WAVE,1,Mod) F(lf2Rate,"LFO 2 Rate",.02f,20,.3f,2,"Hz",Mod) B(lf2Sync,"LFO 2 Sync",0,Mod) C(lf2Div,"LFO 2 Division",AERONA_DIV,2,Mod) F(lf2Depth,"LFO 2 Depth",0,1,1,0,"",Mod) F(lf2Phase,"LFO 2 Phase",0,1,0,0,"",Mod) \
 F(e1A,"Env 1 Attack",.001f,8,.005f,.4f,"s",Mod) F(e1D,"Env 1 Decay",.005f,10,.4f,.8f,"s",Mod) F(e1S,"Env 1 Sustain",0,1,1,0,"",Mod) F(e1R,"Env 1 Release",.005f,12,.09f,.8f,"s",Mod) \
 F(e2A,"Env 2 Attack",.001f,8,.05f,.4f,"s",Mod) F(e2D,"Env 2 Decay",.005f,10,.6f,.8f,"s",Mod) F(e2S,"Env 2 Sustain",0,1,.4f,0,"",Mod) F(e2R,"Env 2 Release",.005f,12,.3f,.8f,"s",Mod) \
 C(clock,"Clock","Host|Internal",0,Seq) F(bpm,"Internal BPM",30,300,110,120,"bpm",Seq) \
 B(seqOn,"Sequencer",0,Seq) C(seqOut,"Seq Target","Notes|Modulation|Both",0,Seq) C(seqDir,"Direction","Forward|Reverse|Ping Pong|Random",0,Seq) C(seqRate,"Seq Rate",AERONA_DIV,11,Seq) F(swing,"Swing",0,1,0,0,"",Seq) I(seqLen,"Steps",1,16,16,Seq) \
 B(arpOn,"Arpeggiator",0,Seq) C(arpMode,"Arp Mode","Up|Down|Up/Down|Random|Chord|Converge|Drunk Walk|Shards|Spiral",0,Seq) I(arpOct,"Octave Range",1,4,1,Seq) F(arpGate,"Arp Gate",.05f,1,.6f,0,"",Seq) I(arpPulses,"Pulses",1,16,16,Seq) I(arpLength,"Cycle",1,16,16,Seq) I(arpRotate,"Rotate",0,15,0,Seq) F(arpChance,"Arp Chance",0,1,1,0,"",Seq) F(arpRatchet,"Arp Ratchet",0,1,0,0,"",Seq) F(arpMutate,"Mutate",0,1,0,0,"",Seq) F(arpAccent,"Accent",0,1,.3f,0,"",Seq) B(arpLatch,"Latch",0,Seq) C(arpRate,"Arp Rate",AERONA_DIV,9,Seq) \
 B(flOn,"Filter",0,Fx) C(flType,"Filter Type","Low Pass|High Pass|Band Pass",0,Fx) F(flCut,"Cutoff",20,20000,8000,900,"Hz",Fx) F(flRes,"Filter Resonance",0,1,.15f,0,"",Fx) F(flDrive,"Filter Drive",0,1,0,0,"",Fx) F(flEnv,"Env 2 Amount",-1,1,0,0,"",Fx) \
 B(saOn,"Saturation",0,Fx) F(saDrive,"Drive",0,1,.3f,0,"",Fx) F(saTone,"Tone",0,1,.6f,0,"",Fx) F(saMix,"Saturation Mix",0,1,1,0,"",Fx) \
 B(chOn,"Chorus",0,Fx) F(chRate,"Chorus Rate",.05f,6,.5f,.8f,"Hz",Fx) F(chDepth,"Chorus Depth",0,1,.5f,0,"",Fx) F(chMix,"Chorus Mix",0,1,.5f,0,"",Fx) \
 B(dlOn,"Delay",0,Fx) F(dlTime,"Delay Time",.01f,2,.35f,.4f,"s",Fx) B(dlSync,"Delay Sync",0,Fx) C(dlDiv,"Delay Division",AERONA_DIV,8,Fx) F(dlFeed,"Delay Feedback",0,.95f,.35f,0,"",Fx) F(dlMix,"Delay Mix",0,1,.25f,0,"",Fx) F(dlMod,"Delay Modulation",0,1,.1f,0,"",Fx) \
 B(rvOn,"Reverb",1,Fx) C(rvMode,"Reverb Mode","Room|Hall|Chamber|Ambient",1,Fx) F(rvSize,"Reverb Size",0,1,.5f,0,"",Fx) F(rvDecay,"Reverb Decay",.2f,20,2.2f,3,"s",Fx) F(rvDamp,"Damping",0,1,.4f,0,"",Fx) F(rvMix,"Reverb Mix",0,1,.18f,0,"",Fx) \
 B(stOn,"Stereo",1,Fx) F(stWidth,"Width",0,2,1,0,"",Fx) F(stBal,"Balance",-1,1,0,0,"",Fx) F(stSpread,"Stereo Spread",0,1,0,0,"",Fx) \
 F(gsShake,"Shake",0,1,0,0,"",Perf) F(gsShakeRate,"Shake Rate",2,14,6.5f,0,"Hz",Perf) F(gsVib,"Vibrato",0,1,0,0,"",Perf) F(gsVibRate,"Vibrato Rate",2,9,5.2f,0,"Hz",Perf) F(gsVibDelay,"Vibrato Onset",0,3,.4f,.6f,"s",Perf) \
 F(gsTrem,"Tremolo",0,1,0,0,"",Perf) F(gsTremRate,"Tremolo Rate",1,16,7,0,"Hz",Perf) F(gsPulse,"Pulse",0,1,0,0,"",Perf) C(gsPulseDiv,"Pulse Division",AERONA_DIV,9,Perf) \
 F(gsCresc,"Cresc / Dim",-1,1,0,0,"",Perf) F(gsCrescTime,"Cresc Time",.1f,20,3,3,"s",Perf) F(gsAccent,"Bellows Accent",0,1,.1f,0,"",Perf) F(gsRevAcc,"Reversal Accent",0,1,.2f,0,"",Perf) F(gsRand,"Gesture Random",0,1,.1f,0,"",Perf) F(gsSens,"Gesture Sens",0,1,.5f,0,"",Perf) F(gsRelease,"Bellows Release",.02f,12,2,2,"s",Perf) \
 C(dySubito,"Subito","Off|Piano|Forte",0,Perf) F(dyContrast,"Dynamic Contrast",0,1,.3f,0,"",Perf) F(dyPhrase,"Phrase Shape",0,1,0,0,"",Perf) F(dyPhraseTime,"Phrase Length",.5f,20,4,4,"s",Perf) F(dyHarm,"Dynamic Harmonics",0,1,.3f,0,"",Perf) \
 C(dyRegSrc,"Reg Switch","Off|Velocity|Bellows|Mod Wheel|Aftertouch|Alternate",0,Perf) C(dyRegAlt,"Alt Register",AERONA_REGS,4,Perf) F(dyRegThr,"Switch Point",0,1,.7f,0,"",Perf) \
 C(arMode,"Articulation",AERONA_ARTIC,0,Perf) C(arSwitch,"Artic Switching","Off|Velocity|MIDI CC|Keyswitch",0,Perf) I(arCC,"Artic CC",0,127,32,Perf) I(arKey,"Keyswitch Base",0,108,12,Perf) C(arSoft,"Soft Artic",AERONA_ARTIC,1,Perf) C(arHard,"Hard Artic",AERONA_ARTIC,6,Perf) F(arSoftThr,"Soft Below",0,1,.35f,0,"",Perf) F(arHardThr,"Hard Above",0,1,.85f,0,"",Perf) \
 F(arDepth,"Artic Amount",0,1,1,0,"",Perf) F(arLength,"Note Length",.25f,4,1,1,"x",Perf) F(arOverlap,"Overlap",0,.5f,.06f,.1f,"s",Perf) F(arTrans,"Transient",0,1,.4f,0,"",Perf) F(arRepeat,"Finger Alternation",0,1,.25f,0,"",Perf) F(arStrum,"Chord Spread",0,.12f,0,.03f,"s",Perf) F(arVar,"Voice Variation",0,1,.15f,0,"",Perf) \
 C(muTuning,"Tuning Style","Register|Dry|Swing|Wet|Musette",0,Perf) F(muWet,"Dry / Wet",0,1,.6f,0,"",Perf) F(muSpread,"Detune Spread",0,1,.5f,0,"",Perf) F(muBeat,"Beating Rate",0,12,0,3,"Hz",Perf) F(muDepth,"Beating Depth",0,1,1,0,"",Perf) F(muBal,"Reed Balance",-1,1,0,0,"",Perf) F(muRegBal,"Register Balance",-1,1,0,0,"",Perf) F(muChar,"Tuning Character",0,1,.2f,0,"",Perf) C(muDouble,"Reed Doubling","Off|Unison|Octave Up|Octave Down",0,Perf) \
 B(meOn,"Mechanics",1,Perf) F(meLevel,"Mech Level",0,1,.35f,0,"",Perf) F(meKey,"Key Click",0,1,.4f,0,"",Perf) F(meButton,"Button Click",0,1,.4f,0,"",Perf) F(meBellows,"Bellows Creak",0,1,.3f,0,"",Perf) F(meValve,"Valve Noise",0,1,.3f,0,"",Perf) F(meReed,"Reed Mechanism",0,1,.2f,0,"",Perf) F(meRattle,"Rattle",0,1,0,0,"",Perf) F(meLeak,"Air Leakage",0,1,.1f,0,"",Perf) F(mePerc,"Percussive Keys",0,1,0,0,"",Perf) F(meBody,"Body Resonance",0,1,.4f,0,"",Perf) \
 F(meRand,"Mech Random",0,1,.4f,0,"",Perf) F(meDens,"Mech Density",0,1,.4f,0,"",Perf) F(meChar,"Mech Character",0,1,.4f,0,"",Perf) F(mePan,"Mech Position",-1,1,0,0,"",Perf) C(meOut,"Mech Output","Via Air|Master FX|Direct|Aux Bus",1,Perf) \
 B(lhOn,"Left Hand",0,Perf) I(lhSplit,"Split Note",24,96,54,Perf) C(lhPattern,"Pattern","Direct|Single Bass|Root-Fifth|Alternating|Walking|Stride|Bass + Chord|Arpeggiated|Ostinato|Rhythmic|Chord Tremolo|Broken Chord|Block Chords",0,Perf) C(lhMap,"Chord Mapping","Fixed Quality|Diatonic|Quality by Octave|Held Notes",0,Perf) C(lhQual,"Quality","Major|Minor|Dominant 7|Diminished",0,Perf) C(lhKey,"Key",AERONA_KEYS,0,Perf) B(lhMinor,"Minor Key",0,Perf) \
 C(lhRate,"Pattern Rate",AERONA_DIV,9,Perf) F(lhGate,"Pattern Gate",.05f,1,.55f,0,"",Perf) I(lhBassOct,"Bass Octave",-2,2,0,Perf) I(lhChordOct,"Chord Octave",-2,2,1,Perf) F(lhLevel,"Left Level",0,1,.75f,0,"",Perf) C(lhReg,"Left Register",AERONA_REGS,0,Perf) \
 I(poCluster,"Cluster Notes",0,5,0,Perf) I(poWidth,"Cluster Step",1,7,1,Perf) C(poOctave,"Octave Doubling","Off|Below|Above|Both",0,Perf) I(poDouble,"Double Note",-12,12,0,Perf) C(poRepeat,"Chord Motion","Off|Repeat|Tremolo",0,Perf) C(poRate,"Motion Rate",AERONA_DIV,11,Perf) B(poLead,"Voice Leading",0,Perf) B(poPedal,"Bass Pedal",0,Perf) \
 F(tuRef,"Reference A4",400,480,440,0,"Hz",Perf) C(tuScale,"Scale",AERONA_SCALES,0,Perf) C(tuRoot,"Scale Root",AERONA_KEYS,0,Perf) F(tuAmt,"Scale Amount",0,1,1,0,"",Perf) F(tuStep,"Key Interval",10,200,100,0,"ct",Perf) \
 C(bdType,"Body","Treble|Cassotto|Bayan|Bandoneon|Harmonium|Concertina|Tin Box",0,Reed) F(bdAmt,"Body Amount",0,1,1,0,"",Reed) F(bdSize,"Body Size",-1,1,0,0,"",Reed) \
 I(acPlayers,"Players",1,4,1,Perf) F(acLoose,"Looseness",0,1,.35f,0,"",Perf) F(acHalf,"Half Key",0,1,0,0,"",Perf) F(acFall,"Key Fall",0,1,.1f,0,"",Perf) F(acScoop,"Reed Scoop",0,1,.25f,0,"",Perf) \
 F(acCipher,"Stuck Reeds",0,1,0,0,"",Perf) F(acOver,"Overtones",0,1,0,0,"",Perf) F(acOverPos,"Overtone Sweep",0,1,.4f,0,"",Perf) F(meGasp,"Bellows Gasp",0,1,.1f,0,"",Perf) \
 F(exAir,"Unpitched Air",0,1,0,0,"",Perf) F(exInst,"Reed Instability",0,1,0,0,"",Perf) F(exIrreg,"Irregular Osc",0,1,0,0,"",Perf) C(exPrepType,"Preparation","Paper Buzz|Felt Mute|Metal Rods|Loose Pins",0,Perf) F(exPrep,"Prep Amount",0,1,0,0,"",Perf) \
 B(riOn,"Rift",0,Rift) F(riMix,"Rift Mix",0,1,1,0,"",Rift) F(riBreed,"Breed",0,1,0,0,"",Rift) F(riChaos,"Chaos",0,1,.2f,0,"",Rift) F(riChaosRate,"Chaos Rate",.02f,12,.5f,.8f,"Hz",Rift) \
 C(riRepMode,"Relic Mode","Stutter|Reverse|Half Speed|Double Speed|Tape Stop|Shuffle|Mutating",6,Rift) C(riRepDiv,"Relic Grid",AERONA_DIV,9,Rift) F(riRepChance,"Relic Chance",0,1,0,0,"",Rift) I(riRepCuts,"Relic Cuts",1,16,4,Rift) \
 F(riBone,"Bones",0,1,0,0,"",Rift) C(riBoneTune,"Bone Tuning","Harmonic|Minor|Bell|Bohlen-Pierce|Primes|Cluster",2,Rift) F(riBoneDecay,"Bone Decay",.05f,12,1.5f,1.5f,"s",Rift) F(riBoneShift,"Bone Shift",-24,24,0,0,"st",Rift) \
 F(riFold,"Fold",0,1,0,0,"",Rift) F(riCrush,"Crush",0,1,0,0,"",Rift) F(riRing,"Ring",0,1,0,0,"",Rift) F(riRingRatio,"Ring Ratio",.1f,9,1.414f,1.5f,"x",Rift) \
 B(sawOn,"Supersaw",0,Rift) F(sawLevel,"Saw Level",-36,12,-4,-10,"dB",Rift) C(sawLayout,"Saw Layout","Classic|Wide|Dense|Asymmetric|Experimental",0,Rift) C(sawMode,"Saw Voices","Poly|Mono|Legato",0,Rift) I(sawOct,"Saw Octave",-2,2,0,Rift) F(sawDens,"Saw Density",1,16,7,0,"",Rift) F(sawDetune,"Saw Detune",0,1,.35f,0,"",Rift) F(sawMix,"Side Saws",0,1,.6f,0,"",Rift) F(sawWidth,"Saw Width",0,1,.8f,0,"",Rift) \
 F(sawSub,"Saw Sub",0,1,0,0,"",Rift) F(sawCut,"Saw Cutoff",0,1,.85f,0,"",Rift) F(sawRes,"Saw Resonance",0,1,.1f,0,"",Rift) F(sawDrive,"Saw Drive",0,1,0,0,"",Rift) F(sawAtt,"Saw Attack",.001f,3,.015f,.2f,"s",Rift) F(sawRel,"Saw Release",.005f,6,.12f,.5f,"s",Rift) F(sawGlide,"Saw Glide",0,1,0,.2f,"s",Rift) F(sawFollow,"Follow Bellows",0,1,.6f,0,"",Rift) \
 B(rdDirt,"Reed Dirt",0,Rift) F(dtFuzz,"Fuzz",0,1,0,0,"",Rift) F(dtFold,"Reed Fold",0,1,0,0,"",Rift) F(dtCrush,"Reed Crush",0,1,0,0,"",Rift) F(dtRing,"Reed Ring",0,1,0,0,"",Rift) F(dtRingHz,"Ring Pitch",10,1000,60,100,"Hz",Rift) F(dtTone,"Dirt Tone",0,1,1,0,"",Rift) F(dtClean,"Clean Low",0,1,0,0,"",Rift) F(dtFollow,"Bellows to Dirt",0,1,0,0,"",Rift) \
 B(sawDirt,"Saw Dirt",0,Rift) F(sdFuzz,"Saw Fuzz",0,1,0,0,"",Rift) F(sdFold,"Saw Fold",0,1,0,0,"",Rift) F(sdCrush,"Saw Crush",0,1,0,0,"",Rift) F(sdRing,"Saw Ring",0,1,0,0,"",Rift) \
 F(exSwarm,"Swarm",0,1,0,0,"",Rift) F(exEvolve,"Evolve",0,1,0,0,"",Rift) F(mcAmt,"Machine",0,1,0,0,"",Rift) C(mcDiv,"Machine Grid",AERONA_DIV,11,Rift) I(mcSteps,"Machine Steps",3,16,16,Rift) B(poDrone,"Drone",0,Rift) \
 F(tpWorn,"Worn Tape",0,1,0,0,"",Rift) C(tpMode,"Tape Mode","Reverse|Half Speed",0,Rift) F(tpMix,"Tape Mix",0,1,0,0,"",Rift) F(tpLen,"Tape Length",.1f,2,.9f,0,"s",Rift) B(stHold,"Stutter",0,Rift) F(stTime,"Stutter Time",.02f,.5f,.2f,0,"s",Rift) F(stRush,"Rush",0,1,.5f,0,"",Rift)

namespace aerona
{
enum class Group { Global, Voice, Reed, Air, Bellows, Midi, Morph, Mod, Seq, Fx, Register, Perf, Rift };
enum class Kind  { Float, Bool, Choice, Int };

namespace P
{
    enum ID : int
    {
       #define AF(id, ...) id,
        AERONA_PARAMS (AF, AF, AF, AF)
       #undef AF
        kStatic
    };
    inline constexpr int kRegisters = 8, kRegFields = 3;             // foot, level, tune
    inline constexpr int kSteps = 16,    kStepFields = 7;            // on, vel, gate, pitch, prob, ratchet, mod
    inline constexpr int kSlots = 12,    kSlotFields = 4;            // source, destination, amount, bipolar
    inline constexpr int kRegBase  = kStatic;
    inline constexpr int kStepBase = kRegBase  + kRegisters * kLayers * kRegFields;
    inline constexpr int kSlotBase = kStepBase + kSteps * kStepFields;
    inline constexpr int kTuneBase = kSlotBase + kSlots * kSlotFields; // per-pitch-class offsets
    inline constexpr int kCount    = kTuneBase + 12;

    enum RegField  { Foot, Level, Tune };
    enum StepField { StOn, StVel, StGate, StPitch, StProb, StRatchet, StMod };
    enum SlotField { SlSrc, SlDst, SlAmt, SlBipolar };

    constexpr int regP  (int r, int l, int f) { return kRegBase  + (r * kLayers + l) * kRegFields + f; }
    constexpr int stepP (int s, int f)        { return kStepBase + s * kStepFields + f; }
    constexpr int slotP (int s, int f)        { return kSlotBase + s * kSlotFields + f; }
}

enum class Src { None, Lfo1, Lfo2, Env1, Env2, Velocity, Aftertouch, ModWheel, BellowsP, BellowsF, Expression, Breath, Sequencer, Random, KeyTrack, ChaosX, ChaosY, Count };
enum class Dst { None, ReedChar, Richness, Detune, AirPressure, Airflow, AirNoise, GrainDens, GrainSize, GrainPos, SpecMotion, FreqShift, MorphPos, Cutoff, Resonance, SatDrive, ChorusMix, DelayMix, DelayFeed, ReverbMix, Width, Pitch, OddEven, ReedLevel, AirLevel, MorphLevel, Shake, Vibrato, Pulse, Beating, MechLevel, Unpitched, Instability, RiftMix, Breed, Bones, Fold, Ring, Repeat, Swarm, Evolve, Machine, Fuzz, Worn, SawLevel, HalfKey, OverPos, OverAmt, BodySize, Count };

using ParamArray = std::array<float, (size_t) P::kCount>;   // plain (denormalised) values
} // namespace aerona
