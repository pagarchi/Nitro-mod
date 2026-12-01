#include "nitrofx/App.h"
#include "nitrofx/TexGen.h"
namespace nfx {
#define RS(state, val) RwRenderStateSet(state, (void*)(val))
static const int kSt = 14;                           // stations along the jet
static RwIm3DVertex gV[(kSt + 1) * 2];
static RwImVertexIndex gI[kSt * 6];
static bool gIdxInit = false;

static void Ribbon(const V3* c, const V3* side, const float* wd, const float* al, float vScale, float vOff, float r, float g, float b) {
    for (int i = 0; i <= kSt; ++i) {
        float s = i / (float)kSt; V3 a = c[i] - side[i] * wd[i], bb = c[i] + side[i] * wd[i];
        int A = (int)clampf(al[i] * 255.f, 0, 255);
        RwIm3DVertexSetPos(&gV[i * 2], a.x, a.y, a.z); RwIm3DVertexSetU(&gV[i * 2], 0.f); RwIm3DVertexSetV(&gV[i * 2], s * vScale + vOff);
        RwIm3DVertexSetRGBA(&gV[i * 2], (int)(r * 255), (int)(g * 255), (int)(b * 255), A);
        RwIm3DVertexSetPos(&gV[i * 2 + 1], bb.x, bb.y, bb.z); RwIm3DVertexSetU(&gV[i * 2 + 1], 1.f); RwIm3DVertexSetV(&gV[i * 2 + 1], s * vScale + vOff);
        RwIm3DVertexSetRGBA(&gV[i * 2 + 1], (int)(r * 255), (int)(g * 255), (int)(b * 255), A);
    }
    if (RwIm3DTransform(gV, (kSt + 1) * 2, nullptr, rwIM3D_VERTEXUV)) { RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, gI, kSt * 6); RwIm3DEnd(); }
}
struct Job { float dist; int idx; };
static bool Farther(const Job& a, const Job& b) { return a.dist > b.dist; }

// ---------------- spray patterns: every emitter can shoot several "lanes" ----------------
struct Lane { float yaw, pitch, side, up, len, wid, alp, cone, ph, spin, sweep, sweepSpd, wave, waveSpd; };   // degrees / metres / seconds
struct Pattern { int n; Lane l[8]; };
static Pattern gPat[kPatternCount]; static bool gPatInit = false;
static Lane NL() { Lane l; l.yaw = l.pitch = l.side = l.up = l.cone = l.ph = l.spin = l.sweep = l.sweepSpd = l.wave = l.waveSpd = 0.f; l.len = l.wid = l.alp = 1.f; return l; }
static void Add(int pi, const Lane& l) { Pattern& p = gPat[pi]; if (p.n < 8) p.l[p.n++] = l; }
static void Fan(int pi, int n, float step, float len = 1.f) { for (int k = 0; k < n; ++k) { Lane l = NL(); float o = k - (n - 1) * 0.5f; l.yaw = o * step; l.len = len * (1.f - 0.05f * fabsf(o)); Add(pi, l); } }   // centre lane longest
static void Comb(int pi, int n, float gap) { for (int k = 0; k < n; ++k) { Lane l = NL(); l.side = (k - (n - 1) * 0.5f) * gap; Add(pi, l); } }
static void InitPatterns() {
    for (int i = 0; i < kPatternCount; ++i) gPat[i].n = 0;
    Lane l;
    Add(0, NL());                                                              // Single Jet
    Fan(1, 2, 14.f);                                                           // Twin Lanes
    Fan(2, 3, 14.f);                                                           // Triple Fan
    Comb(3, 3, 0.12f);                                                         // Triple Parallel
    Fan(4, 5, 9.f);                                                            // Five Fan
    Fan(5, 7, 8.f);                                                            // Seven Fan
    Fan(6, 5, 16.f, 0.95f);                                                    // Wide Sweep
    for (int k = -1; k <= 1; ++k) { l = NL(); l.pitch = k * 10.f; Add(7, l); }  // Vertical Stack
    { const float yy[4] = { -10, 10, 0, 0 }, pp[4] = { 0, 0, -10, 10 }; for (int k = 0; k < 4; ++k) { l = NL(); l.yaw = yy[k]; l.pitch = pp[k]; Add(8, l); } }   // Cross Fire
    for (int k = 0; k < 8; ++k) { l = NL(); l.cone = 14.f; l.ph = k * 0.785398f; l.len = 0.9f; Add(9, l); }                   // Starburst
    l = NL(); Add(10, l); for (int k = 0; k < 6; ++k) { l = NL(); l.cone = 10.f; l.ph = k * 1.047198f; l.len = 0.85f; Add(10, l); }   // Cone Spray
    Comb(11, 2, 0.28f);                                                        // Twin Parallel
    Comb(12, 5, 0.12f);                                                        // Comb
    for (int k = -1; k <= 1; ++k) { l = NL(); l.side = k * 0.30f; l.yaw = -k * 5.f; Add(13, l); }                              // Converge
    l = NL(); l.yaw = 24.f; l.len = 1.1f; Add(14, l); l.yaw = -24.f; Add(14, l);                                               // V Split
    l = NL(); l.len = 1.15f; Add(15, l); l = NL(); l.yaw = 18.f; l.len = 0.75f; Add(15, l); l.yaw = -18.f; Add(15, l);         // Fork
    l = NL(); l.len = 1.2f; Add(16, l); l = NL(); l.side = 0.10f; l.yaw = 10.f; l.len = 0.85f; Add(16, l); l.side = -0.10f; l.yaw = -10.f; Add(16, l);   // Trident
    for (int k = 0; k < 2; ++k) { l = NL(); l.cone = 8.f; l.spin = 5.5f; l.ph = k * 3.14159f; Add(17, l); }                    // Spiral
    for (int k = 0; k < 4; ++k) { l = NL(); l.cone = 8.f; l.spin = (k < 2 ? 5.f : -5.f); l.ph = (k & 1) * 3.14159f; Add(18, l); }   // Double Helix
    l = NL(); l.wave = 0.25f; l.waveSpd = 5.f; Add(19, l);                                                                      // Wave Ribbon
    for (int k = 0; k < 2; ++k) { l = NL(); l.yaw = k ? -4.f : 4.f; l.wave = 0.20f; l.waveSpd = 4.5f; l.ph = k * 3.14159f; Add(20, l); }   // Snake Twins
    for (int k = -1; k <= 1; ++k) { l = NL(); l.yaw = k * 8.f; l.sweep = 22.f; l.sweepSpd = 2.2f; l.ph = k * 0.5f; l.len = 0.95f; Add(21, l); }   // Sweeping Fan
    l = NL(); l.sweep = 35.f; l.sweepSpd = 3.f; Add(22, l);                                                                     // Scan Beam
    { const float yy[5] = { 0, 8, -8, 14, -14 }, pp[5] = { -22, -30, -30, -38, -38 }; for (int k = 0; k < 5; ++k) { l = NL(); l.yaw = yy[k]; l.pitch = pp[k]; l.len = 0.85f; Add(23, l); } }   // Ground Shower
    { const float yy[5] = { 0, 9, -9, 18, -18 }, pp[5] = { 28, 16, 16, 6, 6 }; for (int k = 0; k < 5; ++k) { l = NL(); l.yaw = yy[k]; l.pitch = pp[k]; l.len = 0.9f; Add(24, l); } }      // Fountain
    gPatInit = true;
}

// ---------------- jet mode: "Always On" or "On Nitro" (grows from the emitter outwards while nitro is held, closes when it stops) ----------------
static bool NitroHeld() {
    if (!S.veh) return false;
    HWND h = GetForegroundWindow(); DWORD pid = 0; if (!h) return false; GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) return false;
    return ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_LCONTROL) | GetAsyncKeyState(VK_RCONTROL)) & 0x8000) != 0;   // default "vehicle fire" controls = nitro
}
static float gFront = 0.f, gBack = 0.f, gLastT = 0.f; static bool gActive = false, gPrevHeld = false;
static void UpdateEnvelope() {                                          // nitro envelope shared by every emitter that is set to "On Nitro"
    float dt = S.time - gLastT; gLastT = S.time; if (!(dt > 0.f)) dt = 0.f; if (dt > 0.1f) dt = 0.1f;
    bool held = NitroHeld();
    if (S.menuOpen || S.editMode) { gActive = false; gPrevHeld = held; return; }                              // menu / edit mode preview every jet at full length
    if (held && !gPrevHeld) { gFront = 0.f; gBack = 0.f; gActive = true; }                                    // nitro just fired: start at the emitter
    gPrevHeld = held;
    if (!gActive) return;
    gFront += dt / 0.28f; if (gFront > 1.f) gFront = 1.f;                                                     // front travels origin -> destination
    if (held) gBack = 0.f; else { gBack += dt / 0.30f; if (gBack >= gFront - 1e-3f) { gActive = false; gBack = 0.f; gFront = 0.f; } }   // released: tail follows, jet closes
}

void DrawJets() {
    if (!S.veh || !S.profile.jetEnabled) return;
    if (!gPatInit) InitPatterns();
    UpdateEnvelope();
    V3 vr, vf, vu, vp; if (!VehicleBasis(S.veh, vr, vf, vu, vp)) return;
    if (!gIdxInit) { for (int i = 0; i < kSt; ++i) { int k = i * 6, a = i * 2; gI[k] = a; gI[k + 1] = a + 1; gI[k + 2] = a + 2; gI[k + 3] = a + 1; gI[k + 4] = a + 3; gI[k + 5] = a + 2; } gIdxInit = true; }
    std::vector<Resolved> res; ResolveEmitters(S.profile, res); if (res.empty()) return;
    int totalLanes = 0; for (size_t i = 0; i < res.size(); ++i) { int pi = res[i].src->pattern; totalLanes += gPat[pi < 0 || pi >= kPatternCount ? 0 : pi].n; }
    const bool glowOn = totalLanes <= 192;                                     // many lanes: drop the soft glow layer to keep the frame time stable
    CVector cp = TheCamera.GetPosition(); V3 cam(cp.x, cp.y, cp.z);
    std::vector<Job> jobs; std::vector<V3> origin(res.size());
    for (size_t i = 0; i < res.size(); ++i) { origin[i] = LocalToWorld(S.veh, res[i].pos); Job j; j.dist = vlen(origin[i] - cam); j.idx = (int)i; jobs.push_back(j); }
    std::sort(jobs.begin(), jobs.end(), Farther);                         // far-to-near for blended draws
    float t = S.time; const bool preview = S.menuOpen || S.editMode;
    // render state: REAL depth test against the already-rendered vehicle, no depth write -> body occludes far-side jets
    RS(rwRENDERSTATEZTESTENABLE, TRUE); RS(rwRENDERSTATEZWRITEENABLE, FALSE); RS(rwRENDERSTATEVERTEXALPHAENABLE, TRUE);
    RS(rwRENDERSTATECULLMODE, rwCULLMODECULLNONE); RS(rwRENDERSTATEFOGENABLE, FALSE); RS(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
    RS(rwRENDERSTATETEXTUREADDRESS, rwTEXTUREADDRESSWRAP); RS(rwRENDERSTATETEXTUREFILTER, rwFILTERLINEAR);
    for (size_t jn = 0; jn < jobs.size(); ++jn) {
        const Resolved& r = res[jobs[jn].idx]; const TexSettings& ts = r.src->tex; V3 o = origin[jobs[jn].idx];
        const bool always = preview || r.src->jetMode == JET_ALWAYS;
        if (!always && !gActive) continue;                                     // "On Nitro" emitter while nitro is not firing: closed
        const float fr = always ? 1.f : gFront, bk = always ? 0.f : gBack, span = fr - bk; if (span < 0.02f) continue;
        const Pattern& pat = gPat[r.src->pattern < 0 || r.src->pattern >= kPatternCount ? 0 : r.src->pattern];
        RwTexture* tex = gTex.Get(ts); if (!tex) continue;
        RS(rwRENDERSTATEDESTBLEND, CategoryIsAdditive(ts.category) ? rwBLENDONE : rwBLENDINVSRCALPHA);
        RS(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(tex));
        const float az0 = atan2f(r.hy, r.hx), el0 = r.angle * 0.0174533f, D2R = 0.0174533f;
        const float Lb = 2.6f * (0.6f + 0.4f * ts.power), w0b = 0.085f * (0.75f + 0.25f * ts.power);   // narrow, elongated
        const float bright = clampf(0.55f + 0.45f * ts.power, 0.3f, 1.4f), laneAl = pat.n > 1 ? 0.85f : 1.f;
        for (int ln = 0; ln < pat.n; ++ln) {
            const Lane& la = pat.l[ln];
            float phi = la.ph + la.spin * t, dy = la.yaw + la.cone * cosf(phi) + la.sweep * sinf(la.sweepSpd * t + la.ph), dp = la.pitch + la.cone * sinf(phi);
            float az = az0 + dy * D2R, el = clampf(el0 + dp * D2R, -1.3f, 1.45f);
            V3 dl(cosf(az) * cosf(el), sinf(az) * cosf(el), sinf(el)); V3 d = vnorm(LocalDirToWorld(S.veh, dl));
            V3 sv = cross(d, V3(0, 0, 1)); sv = vlen(sv) < 1e-4f ? V3(1, 0, 0) : vnorm(sv);
            V3 lo = o + sv * la.side + V3(0, 0, 1) * la.up;
            float L = Lb * la.len, w0 = w0b * la.wid;
            V3 c[kSt + 1], sd[kSt + 1]; float wCore[kSt + 1], aCore[kSt + 1], wGlow[kSt + 1], aGlow[kSt + 1], pp[kSt + 1];
            for (int i = 0; i <= kSt; ++i) {
                float u = i / (float)kSt, s = bk + span * u; pp[i] = s;                                  // s = position along the full jet, [bk..fr] is the visible part
                c[i] = lo + d * (L * s) - V3(0, 0, 1) * (0.30f * L * s * s);
                if (la.wave != 0.f) c[i] = c[i] + sv * (la.wave * sinf(la.waveSpd * t + la.ph + s * 7.f) * s);
            }
            for (int i = 0; i <= kSt; ++i) {
                float u = i / (float)kSt, s = pp[i]; V3 tg = vnorm(c[i < kSt ? i + 1 : i] - c[i > 0 ? i - 1 : i]); V3 toCam = vnorm(cam - c[i]);
                V3 svv = cross(tg, toCam); sd[i] = vlen(svv) < 1e-4f ? V3(0, 0, 1) : vnorm(svv);
                float fade = smoothstepf(0.f, 0.06f, s) * powf(1.f - s, 0.7f);
                if (fr < 0.999f) fade *= 1.f - smoothstepf(0.78f, 1.f, u);                            // soft rounded head while it is still travelling
                if (bk > 0.001f) fade *= smoothstepf(0.f, 0.25f, u);                                  // soft tail while it is closing
                wCore[i] = w0 * (1.f - 0.55f * s) + w0 * 0.15f; aCore[i] = clampf(fade * ts.opacity * bright * la.alp * laneAl, 0, 1);
                wGlow[i] = wCore[i] * 3.2f;                     aGlow[i] = clampf(fade * ts.opacity * ts.glow * 0.28f * bright * la.alp * laneAl, 0, 1);
            }
            float scroll = -t * 1.2f * ts.speed;
            if (glowOn && ts.glow > 0.02f) Ribbon(c, sd, wGlow, aGlow, 0.9f, scroll * 0.6f + 0.37f + bk * 0.9f, 1, 1, 1);
            Ribbon(c, sd, wCore, aCore, 1.6f * (span > 0.05f ? span : 0.05f), scroll + bk * 1.6f, 1, 1, 1);
        }
    }
    RS(rwRENDERSTATEZWRITEENABLE, TRUE); RS(rwRENDERSTATEDESTBLEND, rwBLENDINVSRCALPHA); RS(rwRENDERSTATETEXTURERASTER, nullptr);
}
}
