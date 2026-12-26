// Davesons Srecoil - recoil and weapon handling for Fallout: New Vegas
// Copyright (C) 2026 DaveDaveson1
//
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, version 3 of the License.
// It comes with NO WARRANTY, to the extent permitted by law. See LICENSE.txt for the full text.
// SPDX-License-Identifier: GPL-3.0-only

// Davesons Srecoil - xNVSE plugin.
// One physics state for the gun (yaw, pitch, roll, kick) that both swings the first-person model and turns the player's bullets.
// Fallout New Vegas 1.4.0.525 only. Addresses and layouts follow xNVSE, JIP LN and ShowOff.
typedef unsigned char UInt8; typedef unsigned short UInt16; typedef unsigned int UInt32; typedef long long SInt64;
extern "C" int _fltused = 0;
extern "C" __declspec(dllimport) int __stdcall VirtualProtect(void *, UInt32, UInt32, UInt32 *);
extern "C" __declspec(dllimport) UInt32 __stdcall GetFileAttributesA(const char *);
extern "C" __declspec(dllimport) int __stdcall MoveFileExA(const char *, const char *, UInt32);
extern "C" __declspec(dllimport) int __stdcall IsBadReadPtr(const void *, UInt32);
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceCounter(SInt64 *);
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceFrequency(SInt64 *);

struct PluginInfo { UInt32 infoVersion; const char *name; UInt32 version; };
struct NVSEInterface {
	UInt32 nvseVersion, runtimeVersion, editorVersion, isEditor;
	void *RegisterCommand;
	void (*SetOpcodeBase)(UInt32);
	void *(*QueryInterface)(UInt32);
	UInt32 (*GetPluginHandle)();
};
struct Message { const char *sender; UInt32 type, dataLen; void *data; };
struct MessagingInterface { UInt32 version; bool (*RegisterListener)(UInt32, const char *, void (*)(Message *)); };
struct CommandTableInterface { UInt32 version; void *Start, *End, *GetByOpcode, *GetByName, *GetReturnType, *GetRequiredNVSEVersion, *GetParentPlugin; const PluginInfo *(*GetPluginInfoByName)(const char *); };

enum {
	kRuntime = 0x040020D0, kInterface_Messaging = 2, kInterface_CommandTable = 3,
	kMessage_DeferredInit = 18, kMessage_MainGameLoop = 20, kMessage_PreLoadGame = 6,
	kAddr_Player = 0x11DEA3C, kAddr_SceneGraph = 0x11DEB7C, kAddr_VATSMode = 0x11F2258,
	kAddr_LaunchCall = 0x5245BD, // the call that launches a projectile when an actor fires
	kAddr_Launch = 0x9BCA60,
	kAddr_RenderCall = 0x870244, // the call that draws the world and the arms, once everything has been animated (JohnnyGuitar hooks it too)
	 kAddr_IsNode = 0x6815C0, kAddr_BeamTable = 0x108C3C4
};

// ---- values shared with the scripts
enum {
	// inputs
	vActive, vWeight, vKick, vLagHip, vLagAim, vLimitHip, vLimitAim, vFreq, vDamp, vSway, vStrafe, vBullets, vPunch, vModel, vPistol, vView, vBob, vScale, vSteady, vFreeze,
	kNumInputs = 20, vLock = 58, vNewGun = 59, // vLock: 1 keeps the sight point from undoing the tilt
	// outputs
	oYaw = 20, oPitch, oRoll, oBack, oPivot, oHook, oShots, oWasZ, oWasX, oNowZ, oNowX, oFOV, oAim, oEyeX, oEyeY, oEyeZ, oErr, oStep, oWrist, oKick,
	oLate, oHopUp, oHopTip, oHopLeft, oHopSeen, oAction, oThrow, oSeenFar, oSeenTip, oSeenFrames, oSeenMoved, oSight, oGunAhead, oGunBelow, oSightAhead, oSightOff, oBreath, oHolding,
	// the player's own settings from here on, all 1 for normal
	vRise = 60, vSide, vTwist, vBack, vSettle, vViewReturn, vHip, vAimed, vPistols, vLongGuns, vLagHipBy, vLagAimBy, vSwayBy, vMomentum,
	// holding your breath: key held, seconds it lasts, seconds to recover, how steady it is, how shaky the player is afterwards
	vHold, vBreathTime, vBreathRest, vBreathSteady, vBreathTired,
	vSightLong, vSightPistol, vSightUp, // degrees added to aimed shots, for guns whose sights are not quite straight
	oMarkX, oMarkY, // where the next bullet goes, in degrees from the middle of the screen
	vBeam, oBeams, oBeamAxis, oBeamTurned, vKeepFlip, oFlip, // vKeepFlip: big handguns keep their own firing animation.  laser beams stay on the spot they hit
	vGunListed, vGunRaise, vGunRight, // the gun in hand has crooked sights of a known amount: degrees to raise it and turn it right when aimed
	vUntrained, // how far short of the gun's skill and strength requirements the player is, 0 to 1. Holding your breath does that much less
	oFront, oFrontUp, oFrontRight, oFrontFar, // the front sight: 2 found in the model, 3 found but put back on the sight line, 1 taken from the way the sight point faces, 0 neither
	vGunRise, vGunSide, vGunBack, vGunSettle, vGunView, vGunSway, // the player's own settings for the gun in hand, 1 for normal
	vGunOwn, // 1: this gun keeps the recoil of its own animation instead of ours
	oScoped, // looking through a scope that B42 Optics draws on the gun
	vScopeSpread, // degrees a shot through a B42 scope can stray, from the player's skill
	vBreathTick, // the script sets this every frame that time passes
	vPoints, vPointsPer, // action points left, and how many one second of breath is worth. 0: breath leaves them alone
	oPointsUsed, oPointsKept, // action points for the script to take, and 1 while they have to wait for the breath to fill up, 2 while they are being used
	oWobble, // how strong the game's own gun wobble is right now
	oMissing, // how many required mods weren't found
	oVersions, // versions of JIP LN, JohnnyGuitar, ShowOff and UIO, 0 when missing
	vTune = oVersions + 4, // 1 while the player adjusts the sights: the aimed gun is held level and still
	vGunShiftRight, vGunShiftUp, // the player's own corrections for the gun in hand: how far it sits to the right and up when aimed, in game units
	vBoxRight, vBoxUp, // and degrees to move the aiming box and the bullets
	vListRaise, vListRight, // the part of vGunRaise and vGunRight that comes from the list of guns with crooked sights. The rest is the player's own
	vLaser, vLaserRange, vLaserBeam, vLaserSize, // the laser: 0 off, 1 the module on the hand, 2 a laser sight on the gun. How far it reaches in game units, how thick the beam is and how big the dot, both 1 for normal
	oLaserFar, oLaserState, // how far away the dot is, 0 when it hits nothing. State: 2 dot shown, 1 only the beam, 0 off, -1 its model isn't there, -2 the ray couldn't be cast
	oLaserOff, // how far the sight point is from the eye while aiming
	vLaserWorn, // the module is on the hand, whether its laser is on or not
	vLaserDotSee, vLaserBeamSee, // how solid the dot and the beam are, 0 to 1
	oLaserFrom, // where the beam of a gun starts: 4 at the top of the gun, 3 at the beam its model comes with, 2 at its laser sight, 1 under the muzzle, 0 unknown
	vLaserGun, // the gun in hand has a laser sight, whether it is on or not. 2: it sits on top of the gun. 3: only because the player gave it one
	vLampRight, vLampUp, vLampFwd, // the player's own correction for where the beam of this gun starts, in game units along the gun
	oModule, // where the Pip-Boy module hangs: 1 on the first-person hand, 2 on the third-person one, 3 both
	kNumValues
};
// The values live in globals of Srecoil.esp, which the scripts read and write with JIP LN's GetGlobalVariable and SetGlobalVariable, so this
// plugin adds no commands and needs no opcodes. The game keeps globals in saved games and brings old ones back on loading. For that reason the
// plugin works on what the scripts send right where it is (they send all of it again after loading), but keeps its own results here and only
// ever copies them out
static float s_own[kNumValues] = { 0, 3, 60, 0.42f, 0.2f, 10, 2.6f, 2.1f, 0.5f, 0.25f, 0.004f, 1, 0.038f, 1, 0, 1, 1, 1, 1 };

static struct Values { float *at[kNumValues]; float &operator[](int i) { return *at[i]; } } g;
static float *s_out[kNumValues]; // the globals that only receive a copy
static bool Result(int i) // worked out here, for the scripts to read
{
	return (i >= oYaw && i <= oHolding) || i == oMarkX || i == oMarkY || (i >= oBeams && i <= oBeamTurned) || i == oFlip || (i >= oFront && i <= oFrontFar) || i == oScoped || (i >= oPointsKept && i < vTune) || i == oLaserFar || i == oLaserState || i == oLaserOff || i == oLaserFrom || i == oModule;
}
static void Publish() { for (int i = 0; i < kNumValues; i++) if (s_out[i]) *s_out[i] = s_own[i]; }

// ---- maths without a runtime library
// real calls, never inlined: the x87 stack only holds eight numbers and the compiler does not count the ones pushed in here
static __declspec(noinline) float Sin(float x) { __asm { fld x } __asm { fsin } __asm { fstp x } return x; }
static __declspec(noinline) float Cos(float x) { __asm { fld x } __asm { fcos } __asm { fstp x } return x; }
static __declspec(noinline) float Sqrt(float x) { __asm { fld x } __asm { fsqrt } __asm { fstp x } return x; }
static __forceinline float Tan2(float x) { return Sin(x) / Cos(x); }
static __declspec(noinline) float Atan2(float y, float x) { __asm { fld y } __asm { fld x } __asm { fpatan } __asm { fstp x } return x; }
static inline float Abs(float x) { return x < 0 ? -x : x; }
static inline float Clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static const float PI = 3.14159265f, RAD = 0.0174532925f;
struct V3 { float x, y, z; };
struct M3 { float m[9]; };
static V3 Mul(const M3 &a, V3 v) { return { a.m[0]*v.x+a.m[1]*v.y+a.m[2]*v.z, a.m[3]*v.x+a.m[4]*v.y+a.m[5]*v.z, a.m[6]*v.x+a.m[7]*v.y+a.m[8]*v.z }; }
static V3 MulT(const M3 &a, V3 v) { return { a.m[0]*v.x+a.m[3]*v.y+a.m[6]*v.z, a.m[1]*v.x+a.m[4]*v.y+a.m[7]*v.z, a.m[2]*v.x+a.m[5]*v.y+a.m[8]*v.z }; }
static M3 Mul(const M3 &a, const M3 &b) { M3 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i*3+j] = a.m[i*3]*b.m[j] + a.m[i*3+1]*b.m[3+j] + a.m[i*3+2]*b.m[6+j]; return r; }
static M3 TMul(const M3 &a, const M3 &b) { M3 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i*3+j] = a.m[i]*b.m[j] + a.m[3+i]*b.m[3+j] + a.m[6+i]*b.m[6+j]; return r; }
static M3 About(V3 k, float t) // right-handed turn about a unit axis
{
	float c = Cos(t), s = Sin(t), d = 1 - c;
	return { { c+k.x*k.x*d, k.x*k.y*d-k.z*s, k.x*k.z*d+k.y*s, k.y*k.x*d+k.z*s, c+k.y*k.y*d, k.y*k.z*d-k.x*s, k.z*k.x*d-k.y*s, k.z*k.y*d+k.x*s, c+k.z*k.z*d } };
}

// ---- the gun
// Three things move it, each on its own springs:
//   aim     where the hands point it: lags behind turns, sways, drags when strafing
//   recoil  how far the last shots threw the muzzle. A sudden throw that eases back down without bouncing,
//           piling up when shots come faster than it settles (the idea of sGunplay for DayZ, by simonvic)
//   shift   where it sits: x right, y up, z towards the target. Pushed by steps, stops, landings and shots
struct Spring { float x, v; };
static Spring s_yaw, s_pitch, s_roll, r_yaw, r_pitch, r_roll, p_x, p_y, p_z;
static Spring l_yaw, l_pitch, l_back, r_back, r_shake; // l_ is what the shots have piled up, r_ what the gun shows of it
static float s_lastZ, s_lastX, s_time, s_phase, s_aim, s_viewWant, s_viewBack, s_viewSide;
static V3 s_lastPos, s_vel, s_grip;
static float s_breath = 1, s_still = 0, s_tired = 1, s_calm = 1; // s_calm: how much of the gun's wandering is left while holding your breath
static bool s_winded = false, s_holding = false, s_spent = false; // s_spent: breath and action points both ran out
static bool s_fresh = true, s_fired = false, s_gripKnown = false;
static float r_yawNow, r_pitchNow;
// Some big handguns flip up a long way in their own firing animation. Which ones is learned from watching them, hip and aimed apart
struct Flipper { void *weapon; bool aimed; };
static Flipper s_flippers[32];
static UInt32 s_flipperCount = 0;
static void *s_shotWeapon = nullptr;
static bool Flips(void *weapon, bool aimed)
{
	if (weapon) for (UInt32 i = 0; i < s_flipperCount; i++) if (s_flippers[i].weapon == weapon && s_flippers[i].aimed == aimed) return true;
	return false;
}
static bool s_letFlip = false; // this shot is left to the game's animation
static UInt32 s_seed = 12345;
static bool Frozen() { return g[vFreeze] != 0 || g[vTune] != 0; } // no recoil: for testing, and while the sights are adjusted
static float Rand() { s_seed = s_seed * 1664525 + 1013904223; return (float)(int)(s_seed >> 8 & 0xFFFF) / 65535.0f; }

static void Integrate(Spring &s, float target, float freq, float damp, float dt)
{
	float w = 2 * PI * freq;
	int n = (int)(dt * 480) + 1;
	float h = dt / n;
	for (int i = 0; i < n; i++) { s.v += (w * w * (target - s.x) - 2 * damp * w * s.v) * h; s.x += s.v * h; }
}
static void Limit(Spring &s, float limit) // it stops moving outwards at the edge but keeps swinging back
{
	if (s.x > limit) { s.x = limit; if (s.v > 0) s.v = 0; }
	if (s.x < -limit) { s.x = -limit; if (s.v < 0) s.v = 0; }
}
static void Rest()
{
	s_yaw = s_pitch = s_roll = r_yaw = r_pitch = r_roll = p_x = p_y = p_z = l_yaw = l_pitch = l_back = r_back = r_shake = { 0, 0 };
	s_fresh = true; s_fired = s_gripKnown = false; s_still = 0; s_tired = s_calm = 1; s_aim = s_viewWant = s_viewBack = s_viewSide = 0; s_vel = { 0, 0, 0 };
	g[oYaw] = g[oPitch] = g[oRoll] = g[oBack] = g[oMarkX] = g[oMarkY] = 0;
}
static inline float Ease(float dt, float time) { float k = dt / time; return k / (1 + k); }

// Holding your breath uses it up first, and then action points. Afterwards it fills up again out of the action points that are left. With both
// gone, breath comes back by itself and the action points wait until it is full. Only running out of both leaves the player shaking
static void Breathe(float dt, bool canHold)
{
	if (g[vBreathTick] <= 0) { s_holding = false; return; } // menus, loading
	g[vBreathTick] = 0;
	bool using_ = false;
	float lasts = g[vBreathTime], per = g[vPointsPer] > 0 ? g[vPointsPer] : 0, left = g[vPoints];
	s_holding = canHold && g[vHold] != 0 && lasts > 0.05f && !s_winded;
	if (s_holding) {
		if (s_breath > 0) { s_breath -= dt / lasts; if (s_breath < 0) s_breath = 0; }
		else {
			float cost = dt * per;
			if (per > 0 && left > cost && !s_spent) { g[oPointsUsed] += cost; using_ = true; }
			else { s_winded = true; s_holding = false; s_spent = per > 0; }
		}
	}
	else if (s_breath < 1 || s_winded) {
		float more = dt / Clamp(g[vBreathRest], 0.1f, 60); if (more > 1 - s_breath) more = 1 - s_breath;
		s_breath += more;
		if (!s_spent) { float cost = more * lasts * per; g[oPointsUsed] += cost < left ? cost : left; using_ = per > 0 && more > 0; }
		if (s_breath > 0.9999f) { s_breath = 1; s_spent = false; }
		if (s_breath >= 0.5f && g[vHold] == 0) s_winded = false; // and the key has to be let go first
	}
	g[oPointsKept] = s_spent ? 1.0f : using_ ? 2.0f : 0.0f;
	g[oBreath] = s_breath; g[oHolding] = s_holding ? 1.0f : s_winded ? -1.0f : 0.0f; // here, so the bar keeps moving when nothing else runs
}

// angles in degrees: yaw to the right, pitch up. view receives how far recoil pushes the player's own view, in radians
static void Step(float dt, float real, float headingZ, float pitchX, V3 pos, bool aiming, V3 &view)
{
	view = { 0, 0, 0 };
	if (s_fresh) { s_lastZ = headingZ; s_lastX = pitchX; s_lastPos = pos; s_fresh = false; }
	float turn = headingZ - s_lastZ, look = pitchX - s_lastX;
	if (turn > PI) turn -= 2 * PI; else if (turn < -PI) turn += 2 * PI;
	V3 move = { pos.x - s_lastPos.x, pos.y - s_lastPos.y, pos.z - s_lastPos.z };
	s_lastZ = headingZ; s_lastX = pitchX; s_lastPos = pos;
	if (real < 0.0005f || dt <= 0) return;
	turn /= RAD; look /= RAD;
	s_aim += ((aiming ? 1.0f : 0.0f) - s_aim) * Ease(dt, 0.09f);
	float hip = 1 - s_aim, scale = g[vScale], pistol = g[vPistol];
	float weight = Clamp(0.6f + g[vWeight] / 8, 0.6f, 2.2f), slow = 1 / Sqrt(weight);
	float limit = g[vLimitHip] * hip + g[vLimitAim] * s_aim, damp = g[vDamp];

	// the gun stays where it was pointing while the view turns, more so when it's heavy
	float lag = Clamp((g[vLagHip] * g[vLagHipBy] * hip + g[vLagAim] * g[vLagAimBy] * s_aim) * weight * scale, 0, 0.9f) * s_calm;
	s_yaw.x -= turn * lag; s_pitch.x += look * lag; // looking down is positive in the game
	float rate = Clamp(turn / real, -400, 400), tilt = Clamp(look / real, -400, 400); // the mouse is never slowed down

	// walking speed, split into forwards and sideways
	V3 v = { Clamp(move.x / dt, -900, 900), Clamp(move.y / dt, -900, 900), Clamp(move.z / dt, -1500, 1500) }, was = s_vel;
	float k = Ease(dt, 0.05f);
	s_vel = { was.x + (v.x - was.x) * k, was.y + (v.y - was.y) * k, was.z + (v.z - was.z) * k };
	float sz = Sin(headingZ), cz = Cos(headingZ);
	float side = s_vel.x * cz - s_vel.y * sz, dSide = (s_vel.x - was.x) * cz - (s_vel.y - was.y) * sz, dFront = (s_vel.x - was.x) * sz + (s_vel.y - was.y) * cz;
	float speed = Sqrt(s_vel.x * s_vel.x + s_vel.y * s_vel.y), walk = scale * (0.35f + 0.65f * hip) * Clamp(weight, 0.7f, 1.5f), body = walk * g[vMomentum] * s_calm;

	// setting off, stopping and landing all shove it
	p_x.v -= dSide * 0.075f * body; p_z.v -= dFront * 0.06f * body; p_y.v -= Clamp(s_vel.z - was.z, -200, 200) * 0.06f * body;
	s_roll.v -= dSide * 0.18f * body;

	if (s_fired) { s_letFlip = g[vSteady] != 0 && !Frozen() && (g[vGunOwn] != 0 || (pistol != 0 && g[vKeepFlip] != 0 && Flips(s_shotWeapon, aiming))); g[oFlip] = s_letFlip; }
	else if (s_letFlip) { // found out halfway through the first shot: get our own kick out of its way
		float fade = 1 - Ease(dt, 0.05f);
		l_pitch.x *= fade; l_yaw.x *= fade; l_back.x *= fade; r_pitch.x *= fade; r_yaw.x *= fade; r_back.x *= fade; r_roll.x *= fade; r_shake.x *= fade;
	}
	if (Frozen()) s_fired = false;
	// a shot: the muzzle flips up and a little aside, the whole gun jumps back, and some of it reaches the shoulders
	if (s_fired) {
		float power = g[vKick] * (pistol != 0 ? 0.08f * g[vPistols] : 0.062f * g[vLongGuns]) * scale * (g[vHip] * hip + g[vAimed] * s_aim) * (1 - 0.12f * s_aim) * (0.9f + 0.2f * Rand());
		float shown = s_letFlip ? 0.0f : 1.0f, throwUp = power * g[vRise] * g[vGunRise] * shown;
		// every shot also pulls the barrel left or right, whichever way it happens to go, and leans the gun the same way
		float pull = (Rand() > 0.5f ? 1.0f : -1.0f) * (0.35f + 0.65f * Rand()), aside = power * pull * (pistol != 0 ? 0.19f : 0.32f) * g[vSide] * g[vGunSide];
		l_pitch.x += throwUp * Clamp(1 - l_pitch.x / 13, 0.15f, 1); l_yaw.x += aside * shown; // each shot in a burst adds less, so it climbs and then holds
		l_back.x += Clamp(power * g[vPunch] * (pistol != 0 ? 8.5f : 11), 0, 5) * g[vBack] * g[vGunBack] * (1 - 0.6f * s_aim) * shown;
		r_shake.v += shown * power * (Rand() > 0.5f ? 22 : -22); r_roll.v += shown * power * pull * (pistol != 0 ? 9 : 17) * g[vTwist];
		s_viewWant += power * 0.18f * g[vView] * g[vGunView]; s_viewSide += aside * 0.22f * g[vView] * g[vGunView];
		if (l_pitch.x > 16) l_pitch.x = 16;
		s_fired = false;
	}
	{ // the view climbs over the first tenth of a second and gives back a third
		float up = s_viewWant * Ease(dt, 0.05f), across = s_viewSide * Ease(dt, 0.05f), down = s_viewBack * Ease(dt, 0.3f);
		s_viewWant -= up; s_viewSide -= across; s_viewBack += up * g[vViewReturn] - down;
		view = { -(up - down) * RAD, 0, across * RAD };
	}
	{ // damping of 1 never bounces. rest is roughly how long the muzzle takes to come down
		float rest = (pistol != 0 ? 0.25f : 0.3f) * Clamp(weight, 0.8f, 1.5f), settle = Clamp(g[vSettle] * g[vGunSettle], 0.1f, 8) / (PI * rest);
		Integrate(l_pitch, 0, settle, 1, dt); Integrate(l_yaw, 0, settle * 1.15f, 1, dt);
		Integrate(r_pitch, l_pitch.x, 15, 1, dt); Integrate(r_yaw, l_yaw.x, 13, 1, dt);
		Integrate(l_back, 0, 1.9f * Clamp(g[vSettle] * g[vGunSettle], 0.3f, 3), 0.62f, dt); Integrate(r_back, l_back.x, 13, 1, dt); // this one keeps a soft wobble
		Integrate(r_roll, 0, 3.4f, 0.42f, dt); Integrate(r_shake, 0, 7.5f, 0.2f, dt); // a small shiver through the hands
	}

	// holding your breath steadies the gun. Breathe() keeps count of how much is left
	static float aimed = 0; aimed = aiming ? aimed + dt : 0;
	bool tuning = g[vTune] != 0 && aimed > 1.2f; // the first second is needed to learn how the gun rests
	bool holding = s_holding || tuning;
	s_still += ((holding ? 1.0f : 0.0f) - s_still) * Ease(dt, tuning ? 0.12f : holding ? 0.12f + 0.4f * Clamp(g[vUntrained], 0, 1) : 0.3f);
	s_tired += ((s_winded ? 1 + (g[vBreathTired] - 1) * (1 - s_breath) : 1) - s_tired) * Ease(dt, 0.35f);
	g[oBreath] = s_breath; g[oHolding] = s_holding ? 1.0f : s_winded ? -1.0f : 0.0f;
	float calm = s_calm = tuning ? 1 - s_still : 1 - Clamp(g[vBreathSteady], 0, 1) * (1 - Clamp(g[vUntrained], 0, 1)) * s_still;
	if (calm < 0.004f) calm = s_calm = 0;

	// breathing, footsteps
	s_time += dt; if (s_time > 1000) s_time -= 1000;
	float least = pistol != 0 ? 1.5f : 1.15f; // being light doesn't make a gun steady, least of all at arm's length
	float sway = g[vSway] * g[vSwayBy] * g[vGunSway] * (g[oScoped] != 0 ? 0.6f : 1.0f) * calm * s_tired * (weight > least ? weight : least) * (1 + 0.8f * hip) * scale;
	float ty = sway * (Sin(s_time * 1.32f) + 0.35f * Sin(s_time * 3.1f + 0.7f)), tp = sway * 0.8f * (Sin(s_time * 2.64f + 1) + 0.3f * Sin(s_time * 4.7f));
	bool ground = Abs(s_vel.z) < 250;
	if (ground) s_phase += speed * dt * PI / 105; // one step is about 105 units
	if (s_phase > 200 * PI) s_phase -= 200 * PI;
	float stride = ground ? Clamp(speed / 300, 0, 1.4f) * g[vBob] * walk * calm : 0;
	float bx = 0.55f * stride * Sin(s_phase), by = 0.4f * stride * Cos(2 * s_phase);
	float drag = side * g[vStrafe] * body;

	Integrate(s_yaw, ty - drag + 0.9f * stride * Sin(s_phase + 0.6f), g[vFreq] * slow, damp, dt);
	Integrate(s_pitch, tp + 0.6f * stride * Cos(2 * s_phase + 0.5f), g[vFreq] * slow, damp, dt);
	Integrate(s_roll, -side * 0.014f * body - rate * 0.014f * body - 1.1f * stride * Sin(s_phase), 1.9f * slow, 0.55f, dt);
	// it hangs back from quick turns, and sits lower and closer when looking up
	float high = -Sin(pitchX);
	Integrate(p_x, bx - rate * 0.0042f * body, 2.3f * slow, 0.5f, dt);
	Integrate(p_y, by + tilt * 0.0036f * body - 1.1f * high * hip * scale, 2.3f * slow, 0.5f, dt);
	Integrate(p_z, -0.9f * Abs(high) * hip * scale, 3.4f, 0.5f, dt);
	Limit(s_yaw, limit); Limit(s_pitch, limit * 0.9f); Limit(s_roll, 10); Limit(r_yaw, 9); Limit(r_roll, 12);
	float reach = 3.2f * hip + 0.8f * s_aim; Limit(p_x, reach); Limit(p_y, reach); Limit(p_z, 6);
		r_yawNow = r_yaw.x + r_shake.x * 0.35f * Clamp(g[vSide], 0, 1); r_pitchNow = r_pitch.x + Abs(r_shake.x) * 0.12f;
	g[oYaw] = s_yaw.x * calm + r_yawNow; g[oPitch] = s_pitch.x * calm + r_pitchNow; g[oRoll] = s_roll.x * calm + r_roll.x; g[oBack] = r_back.x - p_z.x * calm; g[oKick] = r_pitch.x;
}

// ---- the first-person model
static bool Same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static UInt8 *Find(UInt8 *node, const char *name, int depth)
{
	if (!node || depth > 40) return nullptr;
	const char *own = *(const char **)(node + 8);
	if (own && Same(own, name)) return node;
	if ((*(UInt32 **)node)[3] != kAddr_IsNode) return nullptr;
	UInt8 **kids = *(UInt8 ***)(node + 0xA0);
	UInt32 count = *(UInt16 *)(node + 0xA6);
	if (kids) for (UInt32 i = 0; i < count; i++) if (UInt8 *hit = Find(kids[i], name, depth + 1)) return hit;
	return nullptr;
}
struct Place { M3 r; V3 t; float s; }; // same layout as the game's transforms
static const M3 kIdentity = { { 1,0,0, 0,1,0, 0,0,1 } };
static inline V3 Add(V3 a, V3 b) { return { a.x+b.x, a.y+b.y, a.z+b.z }; }
static inline V3 Sub(V3 a, V3 b) { return { a.x-b.x, a.y-b.y, a.z-b.z }; }
static inline V3 Mul(V3 a, float k) { return { a.x*k, a.y*k, a.z*k }; }
static V3 Apply(const Place &p, V3 v) { return Add(Mul(Mul(p.r, v), p.s), p.t); }
static Place Join(const Place &a, const Place &b) { return { Mul(a.r, b.r), Apply(a, b.t), a.s * b.s }; }
// The exact reverse. The game's joints are never quite pure turns, so turning the rows into columns is not good enough: the arms hang from the
// player's hips, and over that distance an error of a thousandth puts the sights beside the eye
static Place Undo(const Place &p)
{
	const float *m = p.r.m; Place i;
	V3 a = { m[4]*m[8] - m[5]*m[7], m[5]*m[6] - m[3]*m[8], m[3]*m[7] - m[4]*m[6] };
	float d = m[0]*a.x + m[1]*a.y + m[2]*a.z;
	if (d < 0.5f && d > -0.5f) i.r = TMul(p.r, kIdentity); // not a turn at all
	else {
		d = 1 / d;
		i.r = { { a.x*d, (m[2]*m[7] - m[1]*m[8])*d, (m[1]*m[5] - m[2]*m[4])*d, a.y*d, (m[0]*m[8] - m[2]*m[6])*d, (m[2]*m[3] - m[0]*m[5])*d, a.z*d, (m[1]*m[6] - m[0]*m[7])*d, (m[0]*m[4] - m[1]*m[3])*d } };
	}
	i.s = 1 / p.s; i.t = Mul(Mul(i.r, p.t), -i.s); return i;
}
static M3 Square(const M3 &a) // rounding must not build up from frame to frame: make it a pure turn again
{
	V3 x = { a.m[0], a.m[3], a.m[6] }, y = { a.m[1], a.m[4], a.m[7] };
	x = Mul(x, 1 / Sqrt(x.x*x.x + x.y*x.y + x.z*x.z));
	y = Sub(y, Mul(x, x.x*y.x + x.y*y.y + x.z*y.z));
	y = Mul(y, 1 / Sqrt(y.x*y.x + y.y*y.y + y.z*y.z));
	V3 z = { x.y*y.z - x.z*y.y, x.z*y.x - x.x*y.z, x.x*y.y - x.y*y.x };
	return { { x.x, y.x, z.x, x.y, y.y, z.y, x.z, y.z, z.z } };
}
static bool Sane(const Place &p) { for (int i = 0; i < 9; i++) if (!(p.r.m[i] > -1.01f && p.r.m[i] < 1.01f)) return false; return Abs(p.t.x) < 200 && Abs(p.t.y) < 200 && Abs(p.t.z) < 200; }
static Place Turn(const M3 &r, V3 about) { return { r, Sub(about, Mul(r, about)), 1 }; } // turn the world about a point
static Place &Local(UInt8 *node) { return *(Place *)(node + 0x34); }
static Place &World(UInt8 *node) { return *(Place *)(node + 0x68); }
// The world place the game keeps for the gun can be about a tenth of a unit beside where its joints put it when it is drawn:
// enough to put the sights beside the eye. So nothing here is taken from
// the world place of a node, only from the eye down: the root of the arms, and then joint by joint
static UInt8 *s_root = nullptr;
static V3 s_eye = { 0, 0, 0 };
static Place Near(UInt8 *node)
{
	UInt8 *path[48]; int n = 0;
	for (UInt8 *at = node; at && at != s_root && n < 48; at = *(UInt8 **)(at + 0x18)) path[n++] = at;
	if (n == 48 || !s_root || (n && *(UInt8 **)(path[n - 1] + 0x18) != s_root)) { Place w = World(node); w.t = Sub(w.t, s_eye); return w; } // not one of ours
	Place p = World(s_root); p.t = Sub(p.t, s_eye);
	while (n) p = Join(p, Local(path[--n]));
	return p;
}
static void Straighten(UInt8 *node) { if (node) Local(node) = { kIdentity, { 0, 0, 0 }, 1 }; }

static bool s_late = false; // working just before the frame is drawn, so the arms are seen exactly as posed
static M3 s_world = { { 1,0,0, 0,1,0, 0,0,1 } }; // how far the barrel is turned from where the player looks
static M3 s_shotTurn = { { 1,0,0, 0,1,0, 0,0,1 } }; // the same for the next bullet, matched to where the sights are seen
static M3 Aimed(V3 up, V3 right, V3 fwd, float yaw, float pitch, float roll)
{
	return Mul(Mul(About(up, -yaw * RAD), About(right, pitch * RAD)), About(fwd, roll * RAD));
}

// The game's own firing animation hops the whole gun up and down, which hides the recoil above. While a shot plays, the gun is held
// where it was just before the trigger was pulled, so only the recoil moves it. Fingers, bolts and levers still move on their own.
static Place s_rest, s_shown; // where the animation had the gun, seen from the eye
static float s_hold = 0, s_since = 10;
static M3 s_wholeTurn = { { 1,0,0, 0,1,0, 0,0,1 } }; // all of the turn to take out, when the arms alone only take some of it
static bool s_shot = false, s_shownKnown = false, s_shotAimed = false, s_handling = false;
static M3 Part(const M3 &m, float k) // some of a turn
{
	V3 a = { m.m[7] - m.m[5], m.m[2] - m.m[6], m.m[3] - m.m[1] };
	float n = Sqrt(a.x*a.x + a.y*a.y + a.z*a.z);
	if (n < 0.00001f) return kIdentity;
	return About(Mul(a, 1 / n), Atan2(n, m.m[0] + m.m[4] + m.m[8] - 1) * k);
}
// Where this gun rests, from the hip and aimed. A shot fired while it is still on its way back from a reload, or up to the eye, must not
// pin it there: it is led to its resting place instead
static Place s_idle[2];
static bool s_idleKnown[2] = { false, false }, s_settledShot = true, s_wasAiming = false;
static float s_settling = 0, s_learned = 0, s_pinned = 0; // seconds at rest, seconds of resting pose seen, and how firmly a held breath keeps the gun there
static Place s_raw; // the animated pose of the frame before, untouched
static bool s_lastSettled = false;
static bool s_eyeForget = false;
static void Forget() { s_idleKnown[0] = s_idleKnown[1] = false; s_settling = s_learned = s_pinned = 0; s_eyeForget = true; }
static void Lead(Place &from, const Place &to, float k)
{
	M3 off = Mul(to.r, TMul(from.r, kIdentity));
	from.r = Mul(Part(off, k), from.r); from.t = Add(from.t, Mul(Sub(to.t, from.t), k));
}
static float Apart(const M3 &a, const M3 &b) // degrees between two turns
{
	M3 o = Mul(a, TMul(b, kIdentity)); float x = o.m[7] - o.m[5], y = o.m[2] - o.m[6], z = o.m[3] - o.m[1];
	return Abs(Atan2(Sqrt(x*x + y*y + z*z), o.m[0] + o.m[4] + o.m[8] - 1)) / RAD;
}
static M3 SquareSeen(M3 a) // the same for places seen from the eye: right, up, forward is a mirrored set of axes
{
	for (int i = 3; i < 6; i++) a.m[i] = -a.m[i];
	a = Square(a);
	for (int i = 3; i < 6; i++) a.m[i] = -a.m[i];
	return a;
}
static const float kSettled = 0.12f;
static Place Steady(const Place &gun, int action, bool aiming, float dt) // gun: as animated, right/up/forward from the eye
{
	bool firing = action >= 2 && action <= 4;
	s_since += dt;
	if (g[vNewGun] != 0) { g[vNewGun] = 0; Forget(); }
	if (action >= 0 || aiming != s_wasAiming) s_settling = 0;
	else if (s_shownKnown && !s_shot && dt > 0) { // at rest: nothing playing, and hardly moving
		V3 d = Sub(gun.t, s_raw.t); // animation packs keep the gun moving a little all the time, so this can't be too strict
		if (Apart(gun.r, s_raw.r) > 45 * dt + 0.1f || Sqrt(d.x*d.x + d.y*d.y + d.z*d.z) > 30 * dt + 0.05f) s_settling = s_settling * 0.5f; else s_settling += dt;
	}
	if (aiming != s_wasAiming) s_learned = 0;
	s_wasAiming = aiming; s_raw = gun;
	if (s_shot) {
		if (s_shownKnown) { s_rest = s_shown; s_hold = s_letFlip ? 0 : g[vSteady]; }
		if (s_since > 0.6f || !firing || s_hold <= 0) s_settledShot = s_settling > kSettled || s_lastSettled;
		s_since = 0; s_shot = s_handling = false; s_shotAimed = aiming; g[oHopUp] = g[oHopTip] = g[oHopLeft] = g[oThrow] = 0;
	}
	else if (s_hold > 0) {
		// let go when the shot is over, when the player raises or lowers the sights, or when it's time to work the bolt
		bool keep = (firing || s_since < 0.12f) && aiming == s_shotAimed && !(action == 3 && s_since > 0.4f) && !s_handling;
		if (!keep) { s_hold -= s_hold * Ease(dt, aiming == s_shotAimed && !s_handling ? 0.09f : 0.05f) + 0.2f * dt; if (s_hold < 0) s_hold = 0; }
	}
	if (s_hold > 0 && s_idleKnown[s_shotAimed]) {
		const Place &home = s_idle[s_shotAimed];
		if (Apart(home.r, s_rest.r) < 0.1f && Abs(home.t.x - s_rest.t.x) + Abs(home.t.y - s_rest.t.y) + Abs(home.t.z - s_rest.t.z) < 0.02f) s_rest = home;
		else Lead(s_rest, home, Ease(dt, 0.09f));
	}
	// never seen it at rest: take out the sudden part of the shot, and otherwise follow the animation so it can't get stuck
	else if (s_hold > 0 && !s_settledShot) Lead(s_rest, gun, Ease(dt, 0.25f));
	s_lastSettled = s_settling > kSettled;
	if (s_lastSettled && !(aiming && s_idleKnown[1] && s_still > 0.05f)) { // the middle of whatever idle movement there is
		if (!s_idleKnown[aiming]) s_idle[aiming] = gun; else Lead(s_idle[aiming], gun, Ease(dt, Clamp(s_learned * 0.6f, 0.05f, 4)));
		s_idle[aiming].r = SquareSeen(s_idle[aiming].r); s_idle[aiming].s = gun.s; s_idleKnown[aiming] = true; s_learned += dt;
	}
	Place out = gun;
	if (s_hold > 0) {
		M3 off = Mul(s_rest.r, TMul(gun.r, kIdentity));
		// Recoil never turns a long gun more than this. Anything bigger is the player working it, like the swing of a lever action:
		// holding the gun still then would throw the arms about instead. So only this much is ever taken out, and then it lets go.
		// Big revolvers do flip further than that, but at the wrist, so there the wrist takes out what the arms don't
		const float kMostTurn = 20, kMostShift = 20;
		V3 back = Sub(s_rest.t, gun.t); float shift = Sqrt(back.x*back.x + back.y*back.y + back.z*back.z);
		float turnBy = Atan2(Sqrt((off.m[7]-off.m[5])*(off.m[7]-off.m[5]) + (off.m[2]-off.m[6])*(off.m[2]-off.m[6]) + (off.m[3]-off.m[1])*(off.m[3]-off.m[1])), off.m[0] + off.m[4] + off.m[8] - 1) / RAD;
		float someTurn = turnBy > kMostTurn ? kMostTurn / turnBy : 1, someShift = shift > kMostShift ? kMostShift / shift : 1;
		bool wrist = g[vPistol] != 0 && g[vKeepFlip] == 0;
		if ((someTurn < 1 || someShift < 1) && !wrist) {
			s_handling = true;
			if (g[vPistol] != 0 && !Frozen() && firing && !s_letFlip && s_settledShot) {
				s_letFlip = true; g[oFlip] = 1;
				if (s_shotWeapon && s_flipperCount < 32 && !Flips(s_shotWeapon, s_shotAimed)) s_flippers[s_flipperCount++] = { s_shotWeapon, s_shotAimed };
			}
		}
		s_wholeTurn = Mul(Part(off, wrist ? s_hold : s_hold * someTurn), gun.r);
		out.r = Mul(Part(off, s_hold * someTurn), gun.r); out.t = Add(gun.t, Mul(back, s_hold * someShift));
		if (s_since < 0.4f && aiming == s_shotAimed) { // for the log: how far the animation wanted to move it, and how much got through
			V3 d = Sub(gun.t, s_rest.t), l = Sub(out.t, s_rest.t); float up = Sqrt(d.x*d.x + d.y*d.y + d.z*d.z), left = Sqrt(l.x*l.x + l.y*l.y + l.z*l.z);
			float c = Clamp((off.m[0] + off.m[4] + off.m[8] - 1) / 2, -1, 1), tip = Atan2(Sqrt(1 - c * c), c) / RAD;
			if (up > g[oHopUp]) g[oHopUp] = up; if (tip > g[oHopTip]) g[oHopTip] = tip; if (left > g[oHopLeft]) g[oHopLeft] = left;
		}
	}
	// a held breath stops the animation's own breathing too
	bool pin = aiming && s_idleKnown[1] && (action < 0 ? s_lastSettled : firing && s_hold > 0.9f && !s_handling);
	s_pinned += ((pin ? 1.0f : 0.0f) - s_pinned) * Ease(dt, 0.08f); if (!aiming) s_pinned = 0;
	if (s_pinned > 0.001f && s_calm < 0.999f && s_idleKnown[1]) {
		float k = s_pinned * (1 - s_calm);
		M3 off = Mul(s_idle[1].r, TMul(out.r, kIdentity));
		Lead(out, s_idle[1], k); s_wholeTurn = s_hold > 0 ? Mul(Part(off, k), s_wholeTurn) : out.r;
	}
	else if (s_hold <= 0) s_wholeTurn = out.r;
	if (s_since < 0.4f && g[oKick] > g[oThrow]) g[oThrow] = g[oKick];
	s_shown = out; s_shownKnown = true;
	return out;
}

// While aiming, the game slides the arms every frame so that the gun's sight point sits at the eye. That undoes any tilt about the grip
// and turns it into the whole gun sliding up the screen. So the sight point stays behind where it would be without the pose above:
// the game finds it in place and leaves the gun alone.
static UInt8 *s_sight = nullptr;
static Place s_sightOwn, s_sightWant; // its own place in the model, and where it should be seen, around the eye
static bool s_sightReady = false;
// Some firing animations also move ##ISControl, the part the sight point hangs on, to swing the view about the gun. When the gun itself is
// held still that has to be taken out too, or the whole gun jumps about on the screen
static Place s_eyeIdle, s_eyeLast, s_eyeShot; // the sight point on the gun: at rest, one frame ago, and when the shot was fired
static V3 s_expect = { 0, 0, 0 }, s_stale = { 0, 0, 0 }, s_fix = { 0, 0, 0 }; // where the pose puts the gun's sight point, and how far off that turned out to be
static Place s_onGun;
static bool s_eyeIdleKnown = false, s_eyeLastKnown = false, s_frontDue = false;
// The tip of the front sight. Every gun model has its sight point facing down the barrel
static V3 s_front = { 0, 40, 0 }, s_frontSeen; // kept in the gun's own space, so it stays on the gun whatever the sight point does
struct Search { UInt8 *gun; V3 from, right, fwd, up; int pass; float near, far, top, at, side, count, left, wide; };
static void Vertices(UInt8 *node, Search &f, int depth)
{
	if (!node || depth > 40 || (*(UInt32 *)(node + 0x30) & 1)) return; // hidden parts, like mods that aren't fitted, don't count
	if ((*(UInt32 **)node)[3] == kAddr_IsNode) {
		UInt8 **kids = *(UInt8 ***)(node + 0xA0);
		UInt32 count = *(UInt16 *)(node + 0xA6);
		if (kids) for (UInt32 i = 0; i < count; i++) Vertices(kids[i], f, depth + 1);
		return;
	}
	UInt32 kind = *(UInt32 *)node;
	if ((kind != 0x109CD44 && kind != 0x109D454 && kind != 0x109E834) || *(void **)(node + 0xBC)) return; // strips or triangles, not bent by bones
	UInt8 *data = *(UInt8 **)(node + 0xB8);
	if (!data || IsBadReadPtr(data, 0x40)) return;
	UInt32 count = *(UInt16 *)(data + 8);
	const V3 *v = *(const V3 **)(data + 0x20);
	if (!v || !count || IsBadReadPtr(v, count * 12)) return;
	const Place at = Near(node);
	for (UInt32 i = 0; i < count; i++) {
		V3 p = Apply(at, v[i]), q = Sub(p, f.from);
		float ahead = q.x*f.fwd.x + q.y*f.fwd.y + q.z*f.fwd.z, side = q.x*f.right.x + q.y*f.right.y + q.z*f.right.z, high = q.x*f.up.x + q.y*f.up.y + q.z*f.up.z;
		if (f.pass == 0) { if (ahead > f.far) f.far = ahead; if (ahead < f.near) f.near = ahead; }
		else if (ahead < f.far - (f.far - f.near) * 0.4f || Abs(side) > 0.7f) continue;
		else if (f.pass == 1) { if (high > f.top) { f.top = high; f.at = ahead; } }
		else if (high > f.top - 0.06f && Abs(ahead - f.at) < 1.5f) { f.side += side; f.count += 1; if (side < f.left) f.left = side; if (side > f.wide) f.wide = side; }
	}
}
static void FindFront(UInt8 *gun, UInt8 *sight)
{
	UInt8 *on = *(UInt8 **)(sight + 0x18); if (!on) return;
	Place S = Join(Near(on), s_sightOwn); S.r = Square(S.r); // where the model has it: the node itself may have been left behind
	// a few sight points face a little to one side (the Automatic Rifle's by 5 degrees), but every gun is modelled along the axes of its own root
	UInt8 *top = sight;
	for (int i = 0; i < 40 && *(UInt8 **)(top + 0x18) && *(UInt8 **)(top + 0x18) != gun; i++) top = *(UInt8 **)(top + 0x18);
	if (top == sight) top = gun;
	{
		M3 m = Near(top).r; V3 pick[2]; int used = -1, found = 0;
		for (int want = 0; want < 2; want++) { // forward, then up
			V3 a = want == 0 ? V3{ S.r.m[1], S.r.m[4], S.r.m[7] } : V3{ S.r.m[2], S.r.m[5], S.r.m[8] };
			for (int c = 0; c < 3; c++) {
				V3 b = { m.m[c], m.m[3 + c], m.m[6 + c] }; float d = a.x*b.x + a.y*b.y + a.z*b.z;
				if (c != used && Abs(d) > 0.92f) { pick[want] = Mul(b, d > 0 ? 1.0f : -1.0f); used = c; found++; break; }
			}
		}
		if (found == 2) {
			V3 f = pick[0], u = pick[1], r = { f.y*u.z - f.z*u.y, f.z*u.x - f.x*u.z, f.x*u.y - f.y*u.x };
			S.r = Square(M3{ { r.x, f.x, u.x, r.y, f.y, u.y, r.z, f.z, u.z } });
		}
	}
	Place toGun = Join(Undo(Near(gun)), S);
	s_front = Apply(toGun, V3{ 0, 40, 0 }); g[oFront] = 1; g[oFrontUp] = g[oFrontRight] = 0; g[oFrontFar] = 40;
	Search f = { gun, S.t, { S.r.m[0], S.r.m[3], S.r.m[6] }, { S.r.m[1], S.r.m[4], S.r.m[7] }, { S.r.m[2], S.r.m[5], S.r.m[8] }, 0, 1000, -1000, -100, 0, 0, 0, 100, -100 };
	Vertices(gun, f, 0); if (f.far < 5 || f.near > f.far) return;
	f.pass = 1; Vertices(gun, f, 0); if (f.top < -99 || f.at < 4) return;
	f.pass = 2; Vertices(gun, f, 0); if (f.count < 1) return;
	float side = f.side / f.count, up = Atan2(f.top, f.at) / RAD, right = Atan2(side, f.at) / RAD;
	bool mended = false;
	if (Abs(right) > 0.12f) {
		// a front sight sits in line with the rear one, but some guns have other parts right beside it at the same height (the Trail Carbine),
		// and those pull the average to one side. If the points lie on both sides of the sight line, the sight is on that line
		float middle = (f.left + f.wide) / 2;
		side = f.left < 0.02f && f.wide > -0.02f ? 0 : Abs(middle) < Abs(side) ? middle : side;
		right = Atan2(side, f.at) / RAD; mended = true;
	}
	g[oFrontUp] = up; g[oFrontRight] = right; g[oFrontFar] = f.at;
	if (Abs(up) > 2.5f || Abs(right) > 1) return; // that is no front sight
	s_front = Apply(toGun, V3{ side, f.at, f.top }); g[oFront] = mended ? 3 : 2;
}
static bool Within(UInt8 *node, UInt8 *what, int depth)
{
	if (!node || depth > 40) return false;
	if (node == what) return true;
	if ((*(UInt32 **)node)[3] != kAddr_IsNode) return false;
	UInt8 **kids = *(UInt8 ***)(node + 0xA0);
	UInt32 count = *(UInt16 *)(node + 0xA6);
	if (kids) for (UInt32 i = 0; i < count; i++) if (Within(kids[i], what, depth + 1)) return true;
	return false;
}

// All of this is worked out around the eye, in the frame that was last drawn.
// The arms turn about the hand or shoulder, not the eye: that is what lets the player see round the gun as it moves
static void SetShot(V3 up, V3 right, V3 fwd, float tx, float ty) // tx, ty: how far right and up of the middle, as slopes
{
	s_shotTurn = Aimed(up, right, fwd, Atan2(tx, 1) / RAD, Atan2(ty, Sqrt(1 + tx * tx)) / RAD, 0);
	g[oMarkX] = tx / RAD; g[oMarkY] = ty / RAD;
}
static void Pose(UInt8 *arms, UInt8 *wrist, UInt8 *hand, UInt8 *gun, int action, bool aiming, V3 eye, float headingZ, float pitchX, float dt)
{
	float sz = Sin(headingZ), cz = Cos(headingZ), sx = Sin(pitchX), cx = Cos(pitchX);
	V3 fwd = { sz * cx, cz * cx, -sx }, right = { cz, -sz, 0 };
	V3 up = { right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x };
	bool pistol = g[vPistol] != 0;
	M3 aim = Aimed(up, right, fwd, s_yaw.x * s_calm, s_pitch.x * s_calm, s_roll.x * s_calm), throwAll = Aimed(up, right, fwd, r_yawNow, r_pitchNow, r_roll.x);
	s_world = Mul(throwAll, aim);
	V3 point = Mul(s_world, fwd);
	float ahead = point.x*fwd.x + point.y*fwd.y + point.z*fwd.z, tx = (point.x*right.x + point.y*right.y) / ahead, ty = (point.x*up.x + point.y*up.y + point.z*up.z) / ahead;
	SetShot(up, right, fwd, tx, ty);
	if (!arms) return;
	UInt8 *base = *(UInt8 **)(arms + 0x18);
	if (!base || World(base).s < 0.01f) return;
	Place P = Near(base);
	Place before = Join(Join(P, Local(arms)), Undo(P)), clear = Undo(before); // what the last frame's turn did, and its reverse

	M3 calmWhole = kIdentity;
	Place calm = { kIdentity, { 0, 0, 0 }, 1 }; // takes the firing animation's hop back out
	s_sightReady = false;
	if (gun && s_late) {
		Place look = { { { right.x, up.x, fwd.x, right.y, up.y, fwd.y, right.z, up.z, fwd.z } }, { 0, 0, 0 }, 1 };
		Place W = Near(gun);
		if (wrist && *(UInt8 **)(wrist + 0x18)) { // undo last frame's bend of the wrist as well
			Place F = Near(*(UInt8 **)(wrist + 0x18));
			W = Join(Join(Join(F, Undo(Local(wrist))), Undo(F)), W);
		}
		W = Join(clear, W);
		if (g[vSteady] == 0) { s_hold = 0; s_shot = s_shownKnown = false; }
		else {
		Place seen = Join(Undo(look), W), still = Steady(seen, action, aiming, dt);
		if (s_hold > 0 || (s_pinned > 0.001f && s_calm < 0.999f)) { calm = Join(Join(look, Join(still, Undo(seen))), Undo(look)); calm.r = Square(calm.r); calm.s = 1; calm.t = Sub(Apply(look, still.t), Mul(calm.r, W.t)); /* so that the gun still ends up exactly there */ calmWhole = Square(Mul(Mul(look.r, s_wholeTurn), TMul(Mul(look.r, seen.r), kIdentity))); }
		}
		if (s_sight && *(UInt8 **)(s_sight + 0x18) && World(gun).s > 0.01f) {
			Place onGun = Join(Undo(Near(gun)), Join(Near(*(UInt8 **)(s_sight + 0x18)), s_sightOwn));
			if (s_eyeForget) { s_eyeForget = false; s_eyeIdleKnown = s_eyeLastKnown = false; }
			if (s_since == 0) s_eyeShot = s_eyeLastKnown ? s_eyeLast : onGun;
			s_eyeLast = onGun; s_eyeLastKnown = true;
			if (aiming && s_lastSettled && s_hold <= 0) { s_eyeIdle = onGun; s_eyeIdleKnown = true; }
			float held = s_hold; if (s_pinned > 0.001f && s_eyeIdleKnown && s_pinned * (1 - s_calm) > held) held = s_pinned * (1 - s_calm);
			if (aiming && held > 0) { Lead(onGun, s_eyeIdleKnown ? s_eyeIdle : s_eyeShot, held); onGun.r = Square(onGun.r); }
			s_onGun = onGun; s_stale = Sub(Sub(World(gun).t, eye), Near(gun).t);
			s_sightWant = Join(Join(calm, W), onGun); s_sightReady = true; s_frontSeen = Apply(Join(calm, W), s_front);
		}
	}
	else s_shot = false;

	// the hand as the animation alone would have it, smoothed so reloads don't drag the turning point about
	V3 grip = { 9, -9, 24 };
	if (hand) { V3 h = Apply(calm, Apply(clear, Near(hand).t)); grip = { h.x*right.x+h.y*right.y+h.z*right.z, h.x*up.x+h.y*up.y+h.z*up.z, h.x*fwd.x+h.y*fwd.y+h.z*fwd.z }; }
	if (!s_gripKnown) { s_grip = grip; s_gripKnown = true; }
	float k = Ease(dt, 0.12f); s_grip = Add(s_grip, Mul(Sub(grip, s_grip), k));
	#define INVIEW(a, b, c) Add(Add(Mul(right, (a)), Mul(up, (b))), Mul(fwd, (c)))
	V3 held = INVIEW(s_grip.x, s_grip.y, s_grip.z);
	// swinging and swaying turn about the shoulder, or partly about the eye when aiming so the sights stay usable
	V3 shoulder = pistol ? INVIEW(s_grip.x, s_grip.y - 1, s_grip.z - 9) : INVIEW(s_grip.x, s_grip.y + 1, s_grip.z - 15);
	V3 centre = Mul(pistol ? held : shoulder, 1 - 0.55f * s_aim);
	// a shot tips the gun over the hand that holds it: the muzzle comes up, the back end dips, and the player looks down on the top of it
	V3 tip = pistol ? shoulder : INVIEW(s_grip.x, s_grip.y - 1, s_grip.z - 5 + 5 * s_aim);
	// aiming a shouldered gun, the stock runs right past the eye and the game stops drawing it about 10 units away. If the back end
	// rises, the player sees the cut edge and the inside of the gun. So it tips about a point on top, past the stock: the butt goes down
	V3 view = { 0, 0, 0 }; // the sight point is where the game puts the eye
	bool shouldered = !pistol && s_sightReady;
	if (shouldered) {
		view = s_sightWant.t;
		V3 top = Add(view, INVIEW(0, -1.5f, 15));
		tip = Add(tip, Mul(Sub(top, tip), s_aim)); centre = Add(centre, Mul(Sub(top, centre), s_aim));
	}

	bool bend = pistol && wrist && hand;
	s_expect = { 0, 0, 0 };
	const float kArm = 0.25f;
	M3 throwArms = bend ? Aimed(up, right, fwd, r_yawNow * kArm, r_pitchNow * kArm, r_roll.x * kArm) : throwAll;
	Place turned = Join(Turn(throwArms, tip), Turn(aim, centre));
	turned.t = Add(turned.t, INVIEW(p_x.x * s_calm, p_y.x * s_calm - r_back.x * 0.12f + (pistol ? Clamp(r_pitch.x, 0, 16) * 0.06f * s_aim : 0), p_z.x * s_calm - r_back.x * (pistol ? 1 : 1 - 0.55f * s_aim)));
	// guns whose sights point somewhere else than the middle: turn the whole gun about the eye until they don't
	bool crooked = s_sightReady && (g[vGunRaise] != 0 || g[vGunRight] != 0) && s_aim > 0.001f;
	M3 onAim = s_world;
	if (crooked) {
		Place lift = Turn(Aimed(up, right, fwd, g[vGunRight] * s_aim, g[vGunRaise] * s_aim, 0), s_sightWant.t);
		turned = Join(turned, lift); onAim = Mul(s_world, lift.r);
	}
	if (shouldered) { // whatever moved it, the top of the stock may not end up higher at that distance than it was
		const float kNear = 10, kTop = -3.65f;
		V3 a = Sub(Apply(turned, Add(view, INVIEW(0, kTop, 4))), view), b = Sub(Apply(turned, Add(view, INVIEW(0, kTop, 16))), view);
		float az = a.x*fwd.x + a.y*fwd.y + a.z*fwd.z, bz = b.x*fwd.x + b.y*fwd.y + b.z*fwd.z, ay = a.x*up.x + a.y*up.y + a.z*up.z, by = b.x*up.x + b.y*up.y + b.z*up.z;
		if (bz - az > 1) {
			float over = ay + (by - ay) * (kNear - az) / (bz - az) - kTop + Abs(Sin((r_roll.x + s_roll.x * s_calm) * RAD)) * 2.5f;
			// not what the player raised it by: pushing that back down would pull the sights apart
			float own = s_aim * (g[vGunRaise] - g[vListRaise]); if (own > 0) over -= kNear * Tan2(own * RAD);
			if (over > 0) turned.t = Sub(turned.t, Mul(up, (over < 4 ? over : 4) * s_aim));
		}
	}
	// the player's own correction: a sight that sits close to the eye moves further across the screen than one far away, so this lines them up
	if (s_sightReady) turned.t = Add(turned.t, INVIEW(g[vGunShiftRight] * s_aim, g[vGunShiftUp] * s_aim, 0));
	if (s_sightReady) { V3 h = INVIEW(grip.x, grip.y, grip.z); s_expect = bend ? Add(Apply(turned, h), Mul(onAim, Sub(s_sightWant.t, h))) : Apply(turned, s_sightWant.t); }
	if (s_sightReady && s_aim > 0.01f && g[oScoped] == 0) { // through a scope the shot follows the barrel itself
		// Aiming, the gun turns about a point ahead of the eye and shifts a little, so the front sight does not move across the screen
		// by the angle of the gun. Send the bullet where a front sight on the sight line is really seen. The arms are drawn with a
		// narrower lens than the world: 50.6 degrees, measured from the game
		V3 from = s_sightWant.t, bead = Add(from, Mul(fwd, pistol ? 26.0f : 40.0f)), seen;
		// the front sight where this frame's animation really has it. Some models may have a sight point that faces nowhere
		V3 faces = Sub(s_frontSeen, from);
		bool facing = faces.x*fwd.x + faces.y*fwd.y + faces.z*fwd.z > 0.96f * Sqrt(faces.x*faces.x + faces.y*faces.y + faces.z*faces.z);
		if (facing) bead = s_frontSeen; else g[oFront] = 0;
		if (crooked && (!facing || g[oFront] < 2)) bead = Add(bead, Mul(Add(Mul(right, -Tan2(g[vListRight] * RAD)), Mul(up, -Tan2(g[vListRaise] * RAD))), facing ? g[oFrontFar] : pistol ? 26.0f : 40.0f));
		if (bend) { V3 h = INVIEW(grip.x, grip.y, grip.z); seen = Add(Apply(turned, h), Mul(onAim, Sub(bead, h))); }
		else seen = Apply(turned, bead);
		seen = Sub(seen, from);
		float depth = seen.x*fwd.x + seen.y*fwd.y + seen.z*fwd.z, lens = Tan2(Clamp(g[oFOV], 20, 120) * 0.5f * RAD) / 0.4727f;
		if (depth > 5) {
			float sx1 = (seen.x*right.x + seen.y*right.y + seen.z*right.z) / depth * lens + ((g[vGunListed] != 0 ? 0 : pistol ? g[vSightPistol] : g[vSightLong]) + g[vBoxRight]) * RAD;
			float sy1 = (seen.x*up.x + seen.y*up.y + seen.z*up.z) / depth * lens + (g[vSightUp] + g[vBoxUp]) * RAD;
			SetShot(up, right, fwd, tx + (sx1 - tx) * s_aim, ty + (sy1 - ty) * s_aim);
		}
	}
	Place made = Join(Join(Undo(P), Join(turned, calm)), P);
	made.r = Square(made.r); made.s = 1;
	if (!Sane(made)) { g[oErr] = 9; s_hold = 0; s_shownKnown = false; Straighten(arms); Straighten(wrist); return; } // never let a bad number reach the screen
	Place foreNow = wrist && *(UInt8 **)(wrist + 0x18) ? Near(*(UInt8 **)(wrist + 0x18)) : P; V3 handNow = hand ? Near(hand).t : V3{ 0, 0, 0 }; // still with last frame's turn, like the rest
	Local(arms) = made;
	if (wrist) {
		UInt8 *fore = *(UInt8 **)(wrist + 0x18);
		if (bend && fore && World(fore).s > 0.01f) {
			Place F = Join(clear, foreNow);
			V3 h = Apply(clear, handNow);
			// the rest of the flip happens at the wrist, so the hand really bends
			M3 rest = Mul(TMul(Mul(turned.r, calm.r), onAim), calmWhole);
			Place bent = Join(Join(Undo(F), Turn(rest, h)), F);
			bent.r = Square(bent.r); bent.s = 1;
			if (Sane(bent)) Local(wrist) = bent; else Straighten(wrist);
		}
		else Straighten(wrist);
	}
}

struct UpdateData { float time; UInt8 controllers, threaded, particles, morphs, shadows, pad[3]; };
static void Refresh(UInt8 *arms) // carry new local places down to every bone, the way JIP does after moving a node
{
	if (!arms || !s_late) return;
	UpdateData data = { 0, 0, 0, 0, 0, 0, { 0, 0, 0 } };
	((void (__thiscall *)(void *, UpdateData *, UInt32))(*(UInt32 **)arms)[0xA4 / 4])(arms, &data, 0);
}

// What was really on the screen: where the gun is once the frame has been drawn, against where it was before the shot
static UInt8 *s_gunNode = nullptr;
static Place s_before, s_posed;
static bool s_watch = false, s_beforeKnown = false;
static float s_watchTime = 10;
static Place FromEye(UInt8 *gun, V3 eye, float headingZ, float pitchX)
{
	float sz = Sin(headingZ), cz = Cos(headingZ), sx = Sin(pitchX), cx = Cos(pitchX);
	Place look = { { { cz, -sz, 0, sz * cx, cz * cx, -sx, sz * sx, cz * sx, cx } }, { 0, 0, 0 }, 1 }, W = World(gun);
	W.t = Sub(W.t, eye);
	return Join(look, W);
}
// B42 Optics draws the picture in the scope with a second camera. It hangs on the player's view, not on the gun, so the picture and the
// reticle always show the middle of the view. Turned along with the barrel, they show where the shot goes
static bool s_scopeTurned = false;
static M3 s_scopeOwn;
static bool Scoped(UInt8 *gun, bool aiming)
{
	if (!aiming || !gun || !s_sight) return false;
	UInt8 *lens = Find(gun, "B42Lens", 0);
	return lens && Within(lens, s_sight, 0);
}
static void AimScope(UInt8 *root, bool scoped)
{
	if (!scoped && !s_scopeTurned) return;
	UInt8 *mount = root ? Find(root, "ISCO", 0) : nullptr, *on = mount ? *(UInt8 **)(mount + 0x18) : nullptr;
	if (!on) { s_scopeTurned = false; return; }
	static UInt8 *whose = nullptr;
	if (!s_scopeTurned || whose != mount) { if (!scoped) { s_scopeTurned = false; return; } s_scopeOwn = Local(mount).r; whose = mount; }
	Local(mount).r = scoped && g[vBullets] != 0 ? Square(TMul(World(on).r, Mul(s_shotTurn, Mul(World(on).r, s_scopeOwn)))) : s_scopeOwn;
	s_scopeTurned = scoped;
	Refresh(mount);
}
static float Far(V3 a, V3 b) { V3 d = Sub(a, b); return Sqrt(d.x*d.x + d.y*d.y + d.z*d.z); }
static void Watch(V3 eye, V3 rot, float dt)
{
	if (!s_gunNode) { s_beforeKnown = false; return; }
	Place now = FromEye(s_gunNode, eye, rot.z, rot.x);
	if (s_watch) { s_watch = false; if (s_beforeKnown) { s_watchTime = 0; g[oSeenFar] = g[oSeenTip] = g[oSeenFrames] = g[oSeenMoved] = 0; } }
	else s_watchTime += dt;
	if (s_watchTime < 0.4f) {
		M3 off = Mul(now.r, TMul(s_before.r, kIdentity));
		float c = Clamp((off.m[0] + off.m[4] + off.m[8] - 1) / 2, -1, 1), tip = Atan2(Sqrt(1 - c * c), c) / RAD, far = Far(now.t, s_before.t), moved = Far(World(s_gunNode).t, s_posed.t);
		if (far > g[oSeenFar]) g[oSeenFar] = far; if (tip > g[oSeenTip]) g[oSeenTip] = tip;
		if (moved > g[oSeenMoved]) g[oSeenMoved] = moved; // did the game shift it again after it was posed?
		g[oSeenFrames] += 1;
	}
	else { s_before = now; s_beforeKnown = true; }
	g[oHopSeen] = s_watchTime;
}

static void LeaveSight() // put it back, but only if that part still exists: guns get swapped
{
	if (s_sight && s_gunNode && Within(s_gunNode, s_sight, 0)) Local(s_sight) = s_sightOwn;
	s_sight = nullptr; s_sightReady = false;
}
static void FindSight(UInt8 *player, UInt8 *gun)
{
	UInt8 *node = g[vLock] != 0 ? *(UInt8 **)(player + 0xE34) : nullptr;
	if (s_sight && (node != s_sight || s_gunNode != gun)) { s_gunNode = gun; LeaveSight(); } // only look in the model in use: the old one may be gone from memory
	if (!s_sight && node && gun && Within(gun, node, 0)) { s_sight = node; s_sightOwn = Local(node); s_eyeIdleKnown = s_eyeLastKnown = false; s_frontDue = true; FindFront(gun, node); }
	static bool was = false; bool aiming = g[oAim] != 0; // looked for again whenever the sights come up, in case something was fitted
	if (s_sight && aiming && (!was || (s_frontDue && s_lastSettled))) { FindFront(gun, s_sight); s_frontDue = !was; } // and once more when they have settled
	was = aiming;
	g[oSight] = s_sight ? 1.0f : node ? -1.0f : 0.0f;
}
static void HoldSight(UInt8 *gun, V3 eye)
{
	s_fix = { 0, 0, 0 };
	if (!s_sight || !s_sightReady) return;
	UInt8 *on = *(UInt8 **)(s_sight + 0x18);
	// check it against where the gun has really ended up. The eye goes to the point left behind, so any difference shows as crooked sights
	s_fix = Sub(Join(Near(gun), s_onGun).t, s_expect);
	if (s_fix.x*s_fix.x + s_fix.y*s_fix.y + s_fix.z*s_fix.z < 1) s_sightWant.t = Add(s_sightWant.t, s_fix);
	Place want = s_sightWant, parent = Near(on);
	Place mine = Join(Undo(parent), want);
	mine.r = Square(mine.r); mine.s = s_sightOwn.s;
	if (Sane(mine)) { Local(s_sight) = mine; Refresh(s_sight); }
}

// How fast time runs for the player. Bullet time mods and the console slow the whole game down, and the gun has to slow down with it.
// Turbo slows everything except the player, so there the gun keeps its normal speed
static float Speed(UInt8 *player)
{
	float speed = *(float *)0x11AC3A0;
	if (player[0xE21] || !(speed > 0 && speed < 100)) return 1;
	return Clamp(speed, 0.02f, 4);
}
static SInt64 s_freq = 0, s_last = 0;
static UInt32 s_missed = 0;
static float s_wasActive = 0;
static void Frame()
{
	SInt64 now; QueryPerformanceCounter(&now);
	float dt = s_last ? (float)(int)(now - s_last) / (float)(int)s_freq : 0;
	s_last = now; dt = Clamp(dt, 0, 0.05f); g[oStep] = dt;
	UInt8 *player = *(UInt8 **)kAddr_Player;
	if (!player) return;
	float speed = Speed(player), real = dt; dt = Clamp(dt * speed, 0, 0.1f); g[oStep] = dt;
	UInt8 *root = *(UInt8 **)(player + 0x694);
	UInt8 *pivot = root ? Find(root, "GpoPivot", 0) : nullptr;
	UInt8 *wrist = pivot ? Find(pivot, "GpoWrist", 0) : nullptr, *hand = pivot ? Find(pivot, "Bip01 R Hand", 0) : nullptr, *gun = hand ? Find(hand, "Weapon", 0) : nullptr;
	if (!gun) gun = hand;
	g[oPivot] = pivot ? 1.0f : 0.0f; g[oWrist] = wrist ? 1.0f : 0.0f;
	bool aiming = *(void **)(player + 0xE34) != nullptr;
	g[oAim] = aiming; g[oWobble] = *(float *)0x11A3B2C;
	UInt8 *scene = *(UInt8 **)kAddr_SceneGraph;
	UInt8 *camera = scene ? *(UInt8 **)(scene + 0xAC) : nullptr;
	if (scene) g[oFOV] = *(float *)(scene + 0xBC);
	// the script says every frame whether a gun is up. No word for a few frames (menus, loading) means stop
	if (g[vActive] > 0) { s_missed = 0; g[vActive] -= 1; } else s_missed++;
	// nothing here works behind the game's full-screen scope. B42 Optics draws its scopes on the gun instead, but such a gun still counts as
	// scoped, and crouching while aiming makes the game believe its own scope is up
	bool fullScope = player[0x64F] && !(aiming && gun && Find(gun, "B42Lens", 0));
	bool run = s_missed < 3 && !*(UInt32 *)kAddr_VATSMode && !player[0x64A] && !fullScope && camera;
	if (!run || !gun) { s_gunNode = gun; LeaveSight(); s_gunNode = nullptr; }
	s_root = root; if (camera) s_eye = *(V3 *)(camera + 0x8C);
	if (run && gun) { if (s_late) FindSight(player, gun); else s_sight = nullptr; s_gunNode = gun; }
	Breathe(dt, run && aiming && s_aim > 0.5f);
	if (!run) {
		if (s_wasActive) { Rest(); s_hold = 0; s_shot = s_shownKnown = false; Straighten(pivot); Straighten(wrist); Refresh(pivot); AimScope(root, false); }
		g[oScoped] = 0;
		s_wasActive = 0;
		return;
	}
	s_wasActive = 1;
	V3 rot = *(V3 *)(player + 0x24), pos = *(V3 *)(player + 0x30), eye = *(V3 *)(camera + 0x8C);
	UInt8 *process = *(UInt8 **)(player + 0x68);
	int action = process && *(UInt32 *)(process + 0x28) == 0 ? *(short *)(process + 0x2EC) : -1;
	g[oAction] = (float)action;
	V3 view;
	g[oScoped] = Scoped(gun, aiming);
	Step(dt, real, rot.z, rot.x, pos, aiming, view);
	g[oEyeX] = eye.x - pos.x; g[oEyeY] = eye.y - pos.y; g[oEyeZ] = eye.z - pos.z;
	if (g[vModel] != 0) { Pose(pivot, wrist, hand, gun, action, aiming, eye, rot.z, rot.x, dt); Refresh(pivot); HoldSight(gun, eye); AimScope(root, g[oScoped] != 0); }
	else { Pose(nullptr, nullptr, nullptr, nullptr, -1, false, eye, rot.z, rot.x, dt); Straighten(pivot); Straighten(wrist); }
	if (s_late && gun) {
		s_posed = World(gun);
		V3 fwd = { Sin(rot.z) * Cos(rot.x), Cos(rot.z) * Cos(rot.x), -Sin(rot.x) }, d = Sub(World(gun).t, eye);
		g[oGunAhead] = d.x*fwd.x + d.y*fwd.y + d.z*fwd.z; g[oGunBelow] = -(d.z + fwd.z * -g[oGunAhead]);
		if (s_sight) { V3 q = Sub(World(s_sight).t, eye); g[oSightAhead] = q.x*fwd.x + q.y*fwd.y + q.z*fwd.z; g[oSightOff] = Far(q, Mul(fwd, g[oSightAhead])); }
	}
	if (view.x != 0 || view.z != 0) { // recoil climbs the player's own view a little. The gun must not mistake that for a turn
		float x = Clamp(rot.x + view.x, -1.5f, 1.5f), z = rot.z + view.z;
		if (z < 0) z += 2 * PI; else if (z >= 2 * PI) z -= 2 * PI;
		*(float *)(player + 0x24) = x; *(float *)(player + 0x2C) = z;
		s_lastX += x - rot.x; s_lastZ += z - rot.z;
	}
}

// ---- laser beams
// A beam hits the moment it is fired, but the game goes on drawing it for a tenth of a second, fixed to the muzzle. With the gun kicking
// up it sweeps off its target. So until it fades, every beam is turned back to the spot it hit. It still starts at the muzzle
struct Beam { UInt8 *shot; V3 from, dir; float age; int axis; };
static Beam s_beams[8];
static UInt32 s_nextBeam = 0;
static float Dot(V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static float Unit(V3 &a) { float n = Sqrt(Dot(a, a)); if (n > 0.0001f) a = Mul(a, 1 / n); return n; }
static bool IsBeam(UInt8 *shot) { return *(UInt32 *)shot == kAddr_BeamTable && *(void **)(shot + 0xFC) == *(void **)kAddr_Player; } // a deleted one no longer has this table
static void HoldBeams(float dt)
{
	for (Beam &b : s_beams) {
		if (!b.shot) continue;
		b.age += dt;
		if (b.age > 1 || !IsBeam(b.shot)) { b.shot = nullptr; continue; }
		if (g[vBeam] == 0) continue;
		UInt8 *state = *(UInt8 **)(b.shot + 0x64), *node = state ? *(UInt8 **)(state + 0x14) : nullptr;
		if (!node || World(node).s < 0.0001f) continue;
		// where it hit, or a point far down range if it hit nothing
		V3 spot = Add(b.from, Mul(b.dir, 8000));
		if (UInt8 *hit = *(UInt8 **)(b.shot + 0x88)) {
			V3 at = *(V3 *)(hit + 4), way = Sub(at, b.from);
			float far = Unit(way);
			if (far > 30 && far < 60000 && Dot(way, b.dir) > 0.98f) spot = at;
		}
		Place now = World(node);
		V3 want = Sub(spot, now.t);
		if (Unit(want) < 20 || Dot(want, b.dir) < 0.7f) continue;
		// find which way the beam's own model runs. It has to be close to where the shot went
		if (b.axis < 0) {
			float best = 0.9f;
			for (int i = 0; i < 6; i++) {
				V3 a = { now.r.m[i % 3], now.r.m[3 + i % 3], now.r.m[6 + i % 3] };
				float d = Dot(a, b.dir) * (i < 3 ? 1.0f : -1.0f);
				if (d > best) { best = d; b.axis = i; }
			}
			g[oBeamAxis] = (float)b.axis;
			if (b.axis < 0) continue;
		}
		int c = b.axis % 3; float sign = b.axis < 3 ? 1.0f : -1.0f;
		V3 is = { now.r.m[c] * sign, now.r.m[3 + c] * sign, now.r.m[6 + c] * sign };
		V3 turn = { is.y*want.z - is.z*want.y, is.z*want.x - is.x*want.z, is.x*want.y - is.y*want.x };
		float s = Unit(turn), k = Dot(is, want);
		if (s < 0.00005f || k < 0.7f) continue; // already right, or nonsense
		float angle = Atan2(s, k);
		if (angle / RAD > g[oBeamTurned]) g[oBeamTurned] = angle / RAD;
		M3 to = Square(Mul(About(turn, angle), now.r));
		UInt8 *parent = *(UInt8 **)(node + 0x18);
		Local(node).r = parent ? TMul(World(parent).r, to) : to;
		Refresh(node);
	}
}

// ---- the laser
// The dot sits on the line the next bullet will take, so it always lands where the shot goes. A ray along that line from the eye tells how far
// away that is. The dot and the beam are part of the first-person model, which the game draws over the world and through a narrower lens
struct __declspec(align(16)) Ray { float from[4], to[4]; UInt32 a; UInt32 filter; UInt32 b[6]; float far; UInt32 c[27]; };
static_assert(sizeof(Ray) == 0xB0 && __builtin_offsetof(Ray, filter) == 0x24 && __builtin_offsetof(Ray, far) == 0x40 && __builtin_offsetof(Ray, c) == 0x44, "the game's own layout");
static Ray s_ray;
static float s_laserShow = 0;
static V3 s_sightOff = { 0, 0, 0 };
static float Reach(UInt8 *player, V3 from, V3 dir, float range) // how far to whatever is in the way, or -1
{
	void *world = *(void **)0x11DEA10;
	// the player's own collision group, so that the ray doesn't stop at the player
	UInt8 *process = *(UInt8 **)(player + 0x68), *mover = process && *(UInt32 *)(process + 0x28) == 0 ? *(UInt8 **)(process + 0x138) : nullptr;
	UInt8 *proxy = mover ? *(UInt8 **)(mover + 0x594) : nullptr, *body = proxy ? *(UInt8 **)(proxy + 8) : nullptr;
	if (!world || !body) return -1;
	const float unit = 0.142875f;
	for (UInt32 i = 0; i < sizeof(Ray) / 4; i++) ((volatile UInt32 *)&s_ray)[i] = 0;
	V3 to = Add(from, Mul(dir, range));
	s_ray.from[0] = from.x * unit; s_ray.from[1] = from.y * unit; s_ray.from[2] = from.z * unit;
	s_ray.to[0] = to.x * unit; s_ray.to[1] = to.y * unit; s_ray.to[2] = to.z * unit;
	s_ray.filter = (*(UInt32 *)(body + 0x2C) & 0xFFFF0000) | 6; // what a bullet would hit
	s_ray.far = 1; s_ray.c[0] = s_ray.c[3] = 0xFFFFFFFF;
	((void *(__thiscall *)(void *, Ray *, UInt32))0x458440)(world, &s_ray, 1);
	return s_ray.far >= 0 && s_ray.far <= 1 ? s_ray.far * range : -1;
}
static void Hide(UInt8 *node, bool hide) { if (node) { if (hide) *(UInt32 *)(node + 0x30) |= 1; else *(UInt32 *)(node + 0x30) &= ~1u; } }
static void Solid(UInt8 *shape, float k) // how see-through it is
{
	UInt8 *material = shape ? *(UInt8 **)(shape + 0xA4) : nullptr;
	if (material) *(float *)(material + 0x3C) = Clamp(k, 0, 1);
}
static bool Contains(const char *text, const char *part) // part in small letters
{
	if (!text) return false;
	for (; *text; text++) {
		int i = 0;
		for (; part[i]; i++) { char c = text[i]; if (c >= 'A' && c <= 'Z') c += 32; if (c != part[i]) break; }
		if (!part[i]) return true;
	}
	return false;
}
static UInt8 *FindPart(UInt8 *node, const char *part, bool shape, int depth) // a visible piece of the gun with this in its name
{
	if (!node || depth > 40 || (*(UInt32 *)(node + 0x30) & 1)) return nullptr;
	bool parent = (*(UInt32 **)node)[3] == kAddr_IsNode;
	if (parent != shape && Contains(*(const char **)(node + 8), part)) {
		const float *bound = *(const float **)(node + 0x20);
		if (!shape || (bound && bound[3] > 0.05f && bound[3] < 8)) return node;
	}
	if (!parent) return nullptr;
	UInt8 **kids = *(UInt8 ***)(node + 0xA0);
	UInt32 count = *(UInt16 *)(node + 0xA6);
	if (kids) for (UInt32 i = 0; i < count; i++) if (UInt8 *hit = FindPart(kids[i], part, shape, depth + 1)) return hit;
	return nullptr;
}
// Some laser sights come with a short beam as part of the model, always on and always straight ahead. It is hidden, and shows where the lamp is.
// It can be told by its look: see-through, and long and thin
static UInt8 *s_streak = nullptr;
static V3 s_streakFrom = { 0, 0, 0 }; // the end nearer to the grip, in its own space
static UInt8 *FindStreak(UInt8 *node, V3 grip, int depth)
{
	if (!node || depth > 40 || (*(UInt32 *)(node + 0x30) & 1)) return nullptr;
	if ((*(UInt32 **)node)[3] == kAddr_IsNode) {
		UInt8 **kids = *(UInt8 ***)(node + 0xA0);
		UInt32 count = *(UInt16 *)(node + 0xA6);
		if (kids) for (UInt32 i = 0; i < count; i++) if (UInt8 *hit = FindStreak(kids[i], grip, depth + 1)) return hit;
		return nullptr;
	}
	UInt32 kind = *(UInt32 *)node;
	if ((kind != 0x109CD44 && kind != 0x109D454 && kind != 0x109E834) || *(void **)(node + 0xBC)) return nullptr;
	UInt8 *alpha = *(UInt8 **)(node + 0x9C), *data = *(UInt8 **)(node + 0xB8);
	if (!alpha || !(*(UInt16 *)(alpha + 0x18) & 1) || !data || IsBadReadPtr(data, 0x40)) return nullptr;
	UInt32 count = *(UInt16 *)(data + 8);
	const V3 *v = *(const V3 **)(data + 0x20);
	if (!v || count < 3 || IsBadReadPtr(v, count * 12)) return nullptr;
	float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };
	for (UInt32 i = 0; i < count; i++) for (int a = 0; a < 3; a++) { float x = ((const float *)&v[i])[a]; if (x < low[a]) low[a] = x; if (x > high[a]) high[a] = x; }
	int along = 0; for (int a = 1; a < 3; a++) if (high[a] - low[a] > high[along] - low[along]) along = a;
	float length = high[along] - low[along];
	for (int a = 0; a < 3; a++) if (a != along && high[a] - low[a] > length * 0.2f) return nullptr;
	const Place at = Near(node);
	if (length * at.s < 6) return nullptr;
	float one[3], two[3];
	for (int a = 0; a < 3; a++) one[a] = two[a] = (low[a] + high[a]) / 2;
	one[along] = low[along]; two[along] = high[along];
	V3 a = { one[0], one[1], one[2] }, b = { two[0], two[1], two[2] }, x = Sub(Apply(at, a), grip), y = Sub(Apply(at, b), grip);
	s_streakFrom = Dot(x, x) < Dot(y, y) ? a : b;
	return node;
}
static void HideStreak(UInt8 *gun) // the model changes when something is fitted, so it is looked for again when it is gone
{
	static UInt32 wait = 0;
	if (s_streak && (!gun || !Within(gun, s_streak, 0))) s_streak = nullptr;
	// a gun that was only given a laser may have other parts that are long and see-through, like the tubes of an energy weapon: leave those alone
	if (g[vLaserGun] == 0 || g[vLaserGun] > 2.5f) { if (s_streak) { Hide(s_streak, false); s_streak = nullptr; } return; }
	if (!s_streak && gun && ++wait % 10 == 0) s_streak = FindStreak(gun, Near(gun).t, 0);
	if (s_streak) Hide(s_streak, true);
}
// A laser that sits on top of the gun, like the tube on a scope: the front end of whatever is highest
struct Crest { V3 fwd, up, side; float top, far, low, left, right; int pass; };
static void FindCrest(UInt8 *node, Crest &c, int depth)
{
	if (!node || depth > 40 || (*(UInt32 *)(node + 0x30) & 1)) return;
	if ((*(UInt32 **)node)[3] == kAddr_IsNode) {
		UInt8 **kids = *(UInt8 ***)(node + 0xA0);
		UInt32 count = *(UInt16 *)(node + 0xA6);
		if (kids) for (UInt32 i = 0; i < count; i++) FindCrest(kids[i], c, depth + 1);
		return;
	}
	UInt32 kind = *(UInt32 *)node;
	if ((kind != 0x109CD44 && kind != 0x109D454 && kind != 0x109E834) || *(void **)(node + 0xBC)) return;
	UInt8 *data = *(UInt8 **)(node + 0xB8);
	if (!data || IsBadReadPtr(data, 0x40)) return;
	UInt32 count = *(UInt16 *)(data + 8);
	const V3 *v = *(const V3 **)(data + 0x20);
	if (!v || !count || IsBadReadPtr(v, count * 12)) return;
	const Place at = Near(node);
	for (UInt32 i = 0; i < count; i++) {
		V3 p = Apply(at, v[i]); float high = Dot(p, c.up), ahead = Dot(p, c.fwd), across = Dot(p, c.side);
		if (c.pass == 0) { if (high > c.top) c.top = high; }
		else if (high < c.top - 0.35f) continue;
		else if (c.pass == 1) { if (ahead > c.far) c.far = ahead; }
		else if (ahead > c.far - 0.4f) { if (across < c.left) c.left = across; if (across > c.right) c.right = across; if (high < c.low) c.low = high; }
	}
}
// Which way the gun in hand is modelled. Every gun runs along the axes of its own root. Held at the hip it can lean, so its own up is used, not the
// player's. Worked out once for each model, so that a leaning gun can't make it change its mind
struct Axes { V3 fwd, up, side; };
static UInt8 *s_axesOf = nullptr;
static int s_ahead = 1, s_high = 2;
static float s_aheadSign = 1, s_highSign = 1;
static UInt8 *GunAxes(UInt8 *gun, V3 dir, V3 up, Axes &a)
{
	UInt8 **kids = *(UInt8 ***)(gun + 0xA0), *model = nullptr;
	UInt32 count = (*(UInt32 **)gun)[3] == kAddr_IsNode ? *(UInt16 *)(gun + 0xA6) : 0;
	for (UInt32 i = 0; kids && i < count && !model; i++) if (kids[i] && (*(UInt32 **)kids[i])[3] == kAddr_IsNode) model = kids[i];
	if (!model) return nullptr;
	M3 m = Near(model).r;
	if (model != s_axesOf) {
		float best = 0;
		for (int i = 0; i < 3; i++) { float d = Dot({ m.m[i], m.m[3 + i], m.m[6 + i] }, dir); if (Abs(d) > best) { best = Abs(d); s_ahead = i; s_aheadSign = d > 0 ? 1.0f : -1.0f; } }
		best = 0;
		for (int i = 0; i < 3; i++) if (i != s_ahead) { float d = Dot({ m.m[i], m.m[3 + i], m.m[6 + i] }, up); if (Abs(d) > best) { best = Abs(d); s_high = i; s_highSign = d > 0 ? 1.0f : -1.0f; } }
		s_axesOf = model;
	}
	a.fwd = Mul(V3{ m.m[s_ahead], m.m[3 + s_ahead], m.m[6 + s_ahead] }, s_aheadSign);
	a.up = Mul(V3{ m.m[s_high], m.m[3 + s_high], m.m[6 + s_high] }, s_highSign);
	a.side = { a.fwd.y*a.up.z - a.fwd.z*a.up.y, a.fwd.z*a.up.x - a.fwd.x*a.up.z, a.fwd.x*a.up.y - a.fwd.y*a.up.x }; // to the right
	return model;
}
static UInt8 *s_crestOf = nullptr; // the model it was worked out for
static V3 s_crest = { 0, 0, 0 }; // in the space of the gun
static bool TopLamp(UInt8 *gun, V3 dir, V3 up, V3 &at)
{
	Axes a; UInt8 *model = GunAxes(gun, dir, up, a);
	if (!model) return false;
	if (model != s_crestOf) {
		Crest c = {}; c.fwd = a.fwd; c.up = a.up; c.side = a.side;
		c.top = c.far = -1e9f; c.low = c.left = 1e9f; c.right = -1e9f;
		for (c.pass = 0; c.pass < 3; c.pass++) FindCrest(model, c, 0);
		if (c.right < c.left) return false;
		V3 p = Add(Add(Mul(c.fwd, c.far), Mul(c.up, c.top - 0.3f)), Mul(c.side, (c.left + c.right) / 2));
		s_crest = Apply(Undo(Near(gun)), p); s_crestOf = model;
	}
	at = Apply(Near(gun), s_crest); g[oLaserFrom] = 4;
	return true;
}
static bool FindLamp(UInt8 *player, UInt8 *gun, V3 dir, V3 up, V3 &at) // where a laser sight on the gun shines from
{
	g[oLaserFrom] = 0;
	if (!gun) return false;
	if (g[vLaserGun] > 1.5f && g[vLaserGun] < 2.5f && TopLamp(gun, dir, up, at)) return true;
	if (s_streak) { at = Apply(Near(s_streak), s_streakFrom); g[oLaserFrom] = 3; return true; }
	if (UInt8 *sight = FindPart(gun, g[vLaserGun] > 2.5f ? "lasersight" : "laser", true, 0)) { // the middle of the device, moved along with the gun
		Place was = World(gun);
		if (was.s > 0.01f) { at = Apply(Near(gun), Apply(Undo(was), *(V3 *)*(UInt8 **)(sight + 0x20))); V3 d = Sub(at, Near(gun).t); if (Dot(d, d) < 10000) { g[oLaserFrom] = 2; return true; } }
	}
	UInt8 *process = *(UInt8 **)(player + 0x68), *muzzle = process && *(UInt32 *)(process + 0x28) == 0 ? *(UInt8 **)(process + 0x130) : nullptr;
	if (!muzzle || !Within(gun, muzzle, 0)) muzzle = FindPart(gun, "projectilenode", false, 0);
	if (!muzzle) return false;
	at = Sub(Sub(Near(muzzle).t, Mul(up, 1.1f)), Mul(dir, 3)); g[oLaserFrom] = 1;
	return true;
}
static bool GunLamp(UInt8 *player, UInt8 *gun, V3 dir, V3 up, V3 &at) // the same, moved by what the player set for this gun
{
	if (!FindLamp(player, gun, dir, up, at)) return false;
	Axes a;
	if ((g[vLampRight] != 0 || g[vLampUp] != 0 || g[vLampFwd] != 0) && GunAxes(gun, dir, up, a))
		at = Add(at, Add(Add(Mul(a.side, g[vLampRight]), Mul(a.up, g[vLampUp])), Mul(a.fwd, g[vLampFwd])));
	return true;
}
static void Laser(UInt8 *player, V3 rot, float dt)
{
	UInt8 *hand = s_root ? Find(s_root, "Bip01 R Hand", 0) : nullptr, *laser = hand ? Find(hand, "GpoLaser", 0) : nullptr;
	UInt8 *state = *(UInt8 **)(player + 0x64), *body = state ? *(UInt8 **)(state + 0x14) : nullptr, *bodyHand = body && body != s_root ? Find(body, "Bip01 R Hand", 0) : nullptr;
	g[oModule] = (hand && Find(hand, "GpoModule", 0) ? 1.0f : 0.0f) + (bodyHand && Find(bodyHand, "GpoModule", 0) ? 2.0f : 0.0f);
	if (!laser) { g[oLaserState] = g[vLaser] != 0 ? -1.0f : 0.0f; g[oLaserFar] = 0; s_laserShow = 0; return; }
	if (s_wasActive != 0) HideStreak(s_gunNode);
	UInt8 *dot = Find(laser, "GpoDot", 0), *beam = Find(laser, "GpoBeam", 0);
	// not while the hands are busy with something else, like reloading: then the gun isn't pointing there
	int action = (int)g[oAction];
	bool on = g[vLaser] != 0 && s_wasActive != 0 && g[vModel] != 0 && g[oScoped] == 0 && (action < 0 || (action >= 2 && action <= 4 && !s_handling));
	s_laserShow += ((on ? 1.0f : 0.0f) - s_laserShow) * Ease(dt, on ? 0.06f : 0.025f);
	if (!s_wasActive || (!on && s_laserShow < 0.05f)) { s_laserShow = 0; Hide(dot, true); Hide(beam, true); g[oLaserState] = g[oLaserFar] = 0; return; }
	float sz = Sin(rot.z), cz = Cos(rot.z), sx = Sin(rot.x), cx = Cos(rot.x);
	V3 fwd = { sz * cx, cz * cx, -sx }, right = { cz, -sz, 0 }, up = { right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x };
	float tx = g[oMarkX] * RAD, ty = g[oMarkY] * RAD, range = Clamp(g[vLaserRange], 100, 20000);
	V3 dir = Add(fwd, Add(Mul(right, tx), Mul(up, ty))); Unit(dir);
	float far = Reach(player, s_eye, dir, range);
	bool hit = far > 1 && far < range * 0.999f;
	// the same spot on the screen, through the lens of the arms. Past the muzzle of the longest gun, but no further than what it hits
	float lens = Tan2(Clamp(g[oFOV], 20, 120) * 0.5f * RAD) / 0.4727f, depth = hit ? Clamp(far, 30, 110) : 110;
	// aiming, the game draws the arms as seen from the gun's sight point, which is a little beside the eye. The world is still seen from the eye
	if (s_sight) s_sightOff = Near(s_sight).t;
	V3 seenFrom = s_aim > 0.001f && Sane({ kIdentity, s_sightOff, 1 }) ? Mul(s_sightOff, s_aim) : V3{ 0, 0, 0 };
	float beamSee = g[vTune] != 0 && g[vLaserBeamSee] < 0.5f ? 0.5f : g[vLaserBeamSee]; // it has to be seen to be lined up
	V3 spot = Add(Mul(fwd, depth), Add(Mul(right, tx / lens * depth), Mul(up, ty / lens * depth)));
	V3 back = Mul(spot, -1); Unit(back);
	spot = Add(spot, seenFrom);
	V3 lamp = Apply(Near(hand), V3{ 7.668f, -1.823f, 1.647f }); // the front of the module
	bool lampKnown = true;
	if (g[vLaser] > 1.5f) { V3 barrel = Sub(spot, seenFrom); Unit(barrel); lampKnown = GunLamp(player, s_gunNode, barrel, up, lamp); }
	UInt8 *on_ = *(UInt8 **)(laser + 0x18);
	Local(laser) = Undo(Near(on_)); // from here on in the directions of the world, around the eye
	if (dot) {
		// it spreads with distance, but never gets too small to see
		float slope = Clamp(2.0f / (far > 1 ? far : 1), 0.0045f, 0.03f) * Clamp(g[vLaserSize], 0.1f, 5) * s_laserShow;
		V3 x = right, y = { back.y*x.z - back.z*x.y, back.z*x.x - back.x*x.z, back.x*x.y - back.y*x.x }; Unit(y);
		x = { y.y*back.z - y.z*back.y, y.z*back.x - y.x*back.z, y.x*back.y - y.y*back.x };
		Local(dot) = { { { x.x, y.x, back.x, x.y, y.y, back.y, x.z, y.z, back.z } }, spot, slope * depth / lens };
		Solid(dot, g[vLaserDotSee]);
		Hide(dot, !hit || g[vLaserDotSee] <= 0.001f);
	}
	if (beam) { // a flat strip from the lamp to the dot, turned to face the eye
		V3 way = Sub(spot, lamp); float length = Unit(way);
		V3 mid = Sub(Add(lamp, Mul(way, length * 0.3f)), seenFrom), side = { way.y*mid.z - way.z*mid.y, way.z*mid.x - way.x*mid.z, way.x*mid.y - way.y*mid.x };
		bool show = lampKnown && g[vLaserBeam] > 0 && beamSee > 0.001f && length > 5 && Unit(side) > 0.01f;
		if (show) {
			V3 face = { side.y*way.z - side.z*way.y, side.z*way.x - side.x*way.z, side.x*way.y - side.y*way.x };
			// thin across, long down the middle. The size covers the whole length, so the game never thinks it is off the screen
			float thin = 0.11f * Clamp(g[vLaserBeam], 0.1f, 5) * s_laserShow / length;
			side = Mul(side, thin); face = Mul(face, thin);
			Local(beam) = { { { side.x, way.x, face.x, side.y, way.y, face.y, side.z, way.z, face.z } }, lamp, length };
		}
		Solid(beam, beamSee);
		Hide(beam, !show);
	}
	Refresh(laser);
	g[oLaserOff] = Sqrt(Dot(seenFrom, seenFrom)); g[oLaserFar] = hit ? far : 0; g[oLaserState] = far < 0 ? -2.0f : hit ? 2.0f : 1.0f;
}

// Holding the Pip-Boy button switches the laser while the module is worn, but the game still turns its light on first, and the script can only
// take it away again a frame later. So the light is black until the module comes off, and nobody sees it
static UInt8 *s_lamp = nullptr;
static float s_lampFade = 0;
static UInt32 s_lampColour = 0;
static void Darken(bool dark)
{
	if (!dark) {
		if (s_lamp) { *(float *)(s_lamp + 0xB4) = s_lampFade; *(UInt32 *)(s_lamp + 0xA4) = s_lampColour; s_lamp = nullptr; }
		return;
	}
	if (s_lamp) return;
	UInt8 *spell = *(UInt8 **)0x11C358C; // the game's Pip-Boy light is an effect that carries a light
	if (!spell) return;
	UInt8 **link = (UInt8 **)(spell + 0x28);
	for (int i = 0; link && i < 16; link = (UInt8 **)link[1], i++) {
		UInt8 *effect = link[0], *setting = effect ? *(UInt8 **)(effect + 0x14) : nullptr, *light = setting ? *(UInt8 **)(setting + 0x60) : nullptr;
		if (!light || light[4] != 0x1E) light = setting ? *(UInt8 **)(setting + 0x70) : nullptr; // it can be kept in either of two places
		if (!light || light[4] != 0x1E) continue; // 0x1E: a light
		s_lamp = light; s_lampFade = *(float *)(light + 0xB4); s_lampColour = *(UInt32 *)(light + 0xA4);
		*(float *)(light + 0xB4) = 0; *(UInt32 *)(light + 0xA4) = s_lampColour & 0xFF000000;
		return;
	}
}

// ---- bullets
typedef void *(__cdecl *Launch)(void *, void *, void *, void *, float, float, float, float, float, UInt32, UInt32, UInt32, UInt32, float, float, void *);
static Launch g_launch = nullptr;
static void *__cdecl LaunchHook(void *projectile, void *actor, void *combat, void *weapon, float x, float y, float z, float rotZ, float rotX,
	UInt32 a10, UInt32 target, UInt32 alwaysHit, UInt32 ignoreGravity, float momZ, float momX, void *cell)
{
	bool mine = actor && actor == *(void **)kAddr_Player && s_wasActive;
	if (mine) {
		if (!s_fired) { g[oBeams] = g[oBeamTurned] = 0; g[oBeamAxis] = -1; }
		g[oWasZ] = rotZ / RAD; g[oWasX] = rotX / RAD;
		if (g[vBullets] != 0) { // the same turn as the model, applied to the shot itself, so the weapon's own spread is kept
			V3 dir = Mul(s_shotTurn, V3{ Sin(rotZ) * Cos(rotX), Cos(rotZ) * Cos(rotX), -Sin(rotX) });
			rotZ = Atan2(dir.x, dir.y); if (rotZ < 0) rotZ += 2 * PI;
			rotX = Atan2(-dir.z, Sqrt(dir.x * dir.x + dir.y * dir.y));
			if (g[oScoped] != 0 && g[vScopeSpread] > 0) { // unskilled hands: somewhere around the reticle, more often near it
				float far = g[vScopeSpread] * Rand() * (1 - 0.5f * s_still) * RAD, way = 2 * PI * Rand();
				rotX += far * Sin(way); rotZ += far * Cos(way) / Clamp(Cos(rotX), 0.1f, 1);
				if (rotZ < 0) rotZ += 2 * PI; else if (rotZ >= 2 * PI) rotZ -= 2 * PI;
			}
		}
		g[oNowZ] = rotZ / RAD; g[oNowX] = rotX / RAD;
		if (!s_fired) g[oShots] += 1;
		s_fired = s_shot = s_watch = true; s_shotWeapon = weapon; // the kick starts after this shot has left, so it never spoils its own aim
	}
	void *shot = g_launch(projectile, actor, combat, weapon, x, y, z, rotZ, rotX, a10, target, alwaysHit, ignoreGravity, momZ, momX, cell);
	if (mine && shot && IsBeam((UInt8 *)shot)) {
		s_beams[s_nextBeam++ & 7] = { (UInt8 *)shot, { x, y, z }, { Sin(rotZ) * Cos(rotX), Cos(rotZ) * Cos(rotX), -Sin(rotX) }, 0, -1 };
		g[oBeams] += 1;
	}
	return shot;
}
static void InstallHook()
{
	UInt8 *site = (UInt8 *)kAddr_LaunchCall;
	if (*site != 0xE8) { g[oErr] = 1; return; } // not the code we expect: leave the game alone
	UInt32 target = *(UInt32 *)(site + 1) + kAddr_LaunchCall + 5;
	const UInt8 *code = (const UInt8 *)kAddr_Launch;
	if (target == kAddr_Launch && !(code[0] == 0x55 && code[1] == 0x8B && code[2] == 0xEC)) { g[oErr] = 2; return; }
	g_launch = (Launch)target; // the game's function, or another plugin's hook on it
	UInt32 old;
	if (!VirtualProtect(site, 5, 0x40, &old)) { g[oErr] = 3; return; }
	*(UInt32 *)(site + 1) = (UInt32)&LaunchHook - kAddr_LaunchCall - 5;
	VirtualProtect(site, 5, old, &old);
	g[oHook] = 1;
}

typedef void (__thiscall *Render)(void *, void *, UInt32, UInt32);
static Render g_render = nullptr;
// ---- required mods
// Looks for everything this mod needs and names what is missing. It is done here, not in a script, because without JIP LN no script runs.
// If xNVSE itself is missing nothing here runs either
static CommandTableInterface *g_table = nullptr;
static bool s_checked = false;
static UInt32 s_loops = 0;
static bool SameName(const char *a, const char *b)
{
	for (;; a++, b++) {
		char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
		if (x != y) return false;
		if (!x) return true;
	}
}
static bool ModActive(const char *name) // ticked in the load order
{
	UInt8 *data = *(UInt8 **)0x11C3F2C;
	if (!data) return true; // can't tell: say nothing
	UInt32 count = *(UInt32 *)(data + 0x218);
	for (UInt32 i = 0; i < count && i < 0xFF; i++) { const char *mod = ((const char **)(data + 0x21C))[i]; if (mod && SameName(mod + 0x20, name)) return true; }
	return false;
}
static bool s_attached = false;
static void Attach() // finds the globals. The ones the scripts never use don't exist, and stay in the plugin
{
	UInt8 *data = *(UInt8 **)0x11C3F2C;
	if (s_attached || !data) return;
	UInt32 count = *(UInt32 *)(data + 0x218);
	for (UInt32 m = 0; m < count && m < 0xFF; m++) {
		const char *mod = ((const char **)(data + 0x21C))[m];
		if (!mod || !SameName(mod + 0x20, "Srecoil.esp")) continue;
		for (int i = 0; i < kNumValues; i++) {
			UInt8 *form = ((UInt8 *(__cdecl *)(UInt32))0x4839C0)(m << 24 | (0x900 + i));
			if (!form || form[4] != 6) continue; // 6: a global
			float *value = (float *)(form + 0x24);
			*value = s_own[i]; s_attached = true;
			if (Result(i)) s_out[i] = value; else g.at[i] = value;
		}
	}
}
static char s_text[1024];
static UInt32 s_length = 0;
static void Say(const char *line) { while (*line && s_length < sizeof(s_text) - 1) s_text[s_length++] = *line++; s_text[s_length] = 0; }
static void Missing(const char *line) { if (!g[oMissing]) Say("Davesons Srecoil can't work properly. Missing or not switched on:\n\n"); Say(line); Say("\n"); g[oMissing] += 1; }
static void CheckMods()
{
	static const struct { const char *name, *shown; } kPlugins[] = {
		{ "JIP LN NVSE", "JIP LN NVSE Plugin" }, { "JohnnyGuitarNVSE", "JohnnyGuitar NVSE" }, { "ShowOffNVSE Plugin", "ShowOff xNVSE" }, { "UI Organizer Plugin", "UIO - User Interface Organizer" } };
	if (!g_table || !g_table->GetPluginInfoByName) return;
	for (int i = 0; i < 4; i++) {
		const PluginInfo *info = g_table->GetPluginInfoByName(kPlugins[i].name);
		g[oVersions + i] = info ? (float)info->version : 0;
		if (!info) Missing(kPlugins[i].shown);
	}
	if (!ModActive("The Mod Configuration Menu.esp")) Missing("The Mod Configuration Menu (MCM)");
	if (GetFileAttributesA("Data\\NVSE\\Plugins\\Scripts\\ln_MCMExtender.txt") == 0xFFFFFFFF) Missing("MCM Extender");
	if (!ModActive("Srecoil.esp")) Missing("Srecoil.esp (tick it in your load order)");
	if (!g[oMissing] && !g[oHook]) {
		Say("Davesons Srecoil couldn't attach to the game's firing code. Another plugin may be using it.\n\nBullets won't follow the barrel.");
		((bool (*)(const char *, UInt32, UInt32, void *, UInt32, UInt32, float, float, ...))0x703E80)(s_text, 0, 0, (void *)0x5B4A70, 0, 0x17, 0, 0, "OK", nullptr);
	}
	if (g[oMissing]) {
		Say("\nQuit the game, fix these and start it again.");
		((bool (*)(const char *, UInt32, UInt32, void *, UInt32, UInt32, float, float, ...))0x703E80)(s_text, 0, 0, (void *)0x5B4A70, 0, 0x17, 0, 0, "OK", nullptr);
	}
}

static UInt32 s_quiet = 100; // main loops since the last drawn frame
static void __fastcall RenderHook(void *main, void *, void *target, UInt32 menus, UInt32 skipArms)
{
	s_late = true; s_quiet = 0;
	UInt8 *player = *(UInt8 **)kAddr_Player;
	V3 rot = { 0, 0, 0 };
	if (player) rot = *(V3 *)(player + 0x24); // before the recoil climbs it for the next frame
	if (s_freq) { Frame(); HoldBeams(g[oStep]); if (player) Laser(player, rot, g[oStep]); }
	g_render(main, target, menus, skipArms);
	UInt8 *scene = *(UInt8 **)kAddr_SceneGraph, *camera = scene ? *(UInt8 **)(scene + 0xAC) : nullptr;
	if (s_freq && player && camera) Watch(*(V3 *)(camera + 0x8C), rot, g[oStep]);
	Publish();
}
static void InstallRenderHook()
{
	UInt8 *site = (UInt8 *)kAddr_RenderCall;
	if (*site != 0xE8) return; // fall back to working at the start of the frame
	UInt32 old;
	g_render = (Render)(*(UInt32 *)(site + 1) + kAddr_RenderCall + 5);
	if (!VirtualProtect(site, 5, 0x40, &old)) return;
	*(UInt32 *)(site + 1) = (UInt32)&RenderHook - kAddr_RenderCall - 5;
	VirtualProtect(site, 5, old, &old);
	g[oLate] = 1;
}

static bool s_loading = false;
static void OnMessage(Message *msg)
{
	if (msg->type == kMessage_DeferredInit) { MoveFileExA("Data\\Srecoil\\log.txt", "Data\\Srecoil\\log of the last game.txt", 1); /* every run of the game gets its own log. After a crash the last one is still there */ QueryPerformanceFrequency(&s_freq); SInt64 now; QueryPerformanceCounter(&now); s_seed ^= (UInt32)now; g[vLock] = 1; for (int i = vRise; i <= vMomentum; i++) g[i] = 1; g[vViewReturn] = 0.33f; g[vBeam] = g[vKeepFlip] = 1; for (int i = vGunRise; i <= vGunSway; i++) g[i] = 1; g[vBreathRest] = 6; g[vBreathSteady] = 1; g[vBreathTired] = 1.6f; g[vLaserRange] = 2100; g[vLaserDotSee] = 1; g[vLaserBeamSee] = 0.5f; g[vLaserBeam] = g[vLaserSize] = 1; InstallHook(); InstallRenderHook(); Attach(); Publish(); }
	else if (msg->type == kMessage_PreLoadGame) { s_loading = true; g[vLaser] = g[vLaserWorn] = g[vLaserGun] = 0; s_streak = s_crestOf = s_axesOf = nullptr; Darken(false); Rest(); s_breath = 1; s_winded = s_spent = s_holding = false; g[vActive] = 0; s_wasActive = 0; s_missed = 100; Forget(); for (Beam &b : s_beams) b.shot = nullptr; s_sight = s_gunNode = nullptr; s_sightReady = false; s_hold = 0; s_shot = s_shownKnown = false; }
	else if (msg->type == kMessage_MainGameLoop && s_freq) {
		if (!s_attached) Attach();
		Darken(g[vLaserWorn] != 0);
		if (s_loading) { s_loading = false; g[oPointsUsed] = 0; } // the save brought an old one back
		Publish(); 
		if (!s_checked) { // wait for the main menu, or for a game that was loaded some other way. A pop-up before that would be lost
			bool menu = *(UInt8 *)(0x11F308F + 0x3F5) != 0;
			UInt8 *player = *(UInt8 **)kAddr_Player;
			if ((menu || (player && *(void **)(player + 0x40))) && ++s_loops > 60) { s_checked = true; CheckMods(); }
		}
		if (++s_quiet > 5) { s_late = false; Frame(); } }
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NVSEInterface *nvse, PluginInfo *info)
{
	info->infoVersion = 1; info->name = "Srecoil"; info->version = 110;
	return nvse->isEditor || nvse->runtimeVersion == kRuntime;
}
extern "C" __declspec(dllexport) bool NVSEPlugin_Load(NVSEInterface *nvse)
{
	if (nvse->isEditor) return true;
	for (int i = 0; i < kNumValues; i++) g.at[i] = &s_own[i];
	g_table = (CommandTableInterface *)nvse->QueryInterface(kInterface_CommandTable);
	MessagingInterface *messaging = (MessagingInterface *)nvse->QueryInterface(kInterface_Messaging);
	return messaging && messaging->RegisterListener(nvse->GetPluginHandle(), "NVSE", OnMessage);
}
extern "C" int __stdcall DllMain(void *, UInt32, void *) { return 1; }
