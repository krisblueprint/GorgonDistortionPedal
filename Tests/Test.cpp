#include "PluginProcessor.h"
#include <cstdio>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static int fails = 0;
static void check (bool ok, const String& s) { printf ("%s %s\n", ok ? "ok  " : "FAIL", s.toRawUTF8()); if (! ok) ++fails; }

struct Rig
{
    std::unique_ptr<GorgonProcessor> p { static_cast<GorgonProcessor*> (createPluginFilter()) };
    void set (const char* id, float v) { auto* q = p->apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    void unity() { set ("level", 0); }
    void flat() { set ("low", 0); set ("grind", 0); set ("gate", 0); }
    AudioBuffer<float> run (const AudioBuffer<float>& in, double sr = 48000, int bs = 256)
    {
        p->setRateAndBufferSizeDetails (sr, bs);
        p->prepareToPlay (sr, bs);
        AudioBuffer<float> out (2, in.getNumSamples()), b;
        MidiBuffer m;
        for (int i = 0; i < in.getNumSamples(); i += bs)
        {
            const int n = jmin (bs, in.getNumSamples() - i);
            b.setSize (jmax (2, in.getNumChannels()), n);
            for (int c = 0; c < b.getNumChannels(); ++c) b.copyFrom (c, 0, in, jmin (c, in.getNumChannels() - 1), i, n);
            p->processBlock (b, m);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, i, b, c, 0, n);
        }
        return out;
    }
};

// Eenvoudige snaarsynthese (Karplus-Strong), kwintakkoord op lage E
static AudioBuffer<float> guitar (double sr, double secs)
{
    AudioBuffer<float> b (1, (int) (sr * secs)); b.clear();
    Random rnd (5);
    for (double f : { 82.41, 123.47, 164.81 })
    {
        std::vector<float> d ((size_t) (sr / f)); for (auto& v : d) v = rnd.nextFloat() * 2 - 1;
        size_t k = 0; float lp = 0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const size_t nx = (k + 1) % d.size();
            const float y = d[k]; d[k] = 0.4985f * (d[k] + d[nx]); k = nx;
            lp += 0.35f * (y - lp);
            b.addSample (0, i, lp);
        }
    }
    b.applyGain (0.3f / b.getMagnitude (0, b.getNumSamples()));
    return b;
}
static float db (float v) { return Decibels::gainToDecibels (v); }
static void dump (const char* f, const AudioBuffer<float>& b)
{ if (auto* h = fopen (f, "wb")) { fwrite (b.getReadPointer (0), 4, (size_t) b.getNumSamples(), h); fclose (h); } }

int main()
{
    ScopedJuceInitialiser_GUI gui;
    const auto gtr = guitar (48000, 3);
    const int N = gtr.getNumSamples();
    printf ("ingang rms %.1f dB\n", db (gtr.getRMSLevel (0, 0, N)));

    { Rig r; r.set ("bypass", 1); auto o = r.run (gtr); const int L = r.p->getLatencySamples(); float e = 0;
      for (int i = L; i < N; ++i) e = jmax (e, std::abs (o.getSample (0, i) - gtr.getSample (0, i - L)));
      check (e == 0, "bypass is bit-gelijk, latency " + String (L)); }
    { Rig r; r.set ("gate", 0); r.unity(); r.set ("blend", 100); auto o = r.run (gtr); const int L = r.p->getLatencySamples(); float e = 0;
      for (int i = L; i < N; ++i) e = jmax (e, std::abs (o.getSample (0, i) - gtr.getSample (0, i - L)));
      check (e < 1e-6f, "blend 100% geeft clean signaal");
      r.set ("polarity", 1); o = r.run (gtr); e = 0;
      for (int i = L; i < N; ++i) e = jmax (e, std::abs (o.getSample (0, i) + gtr.getSample (0, i - L)));
      check (e < 1e-6f, "polarity keert de loop om"); }
    { Rig r; auto l = r.p->getBusesLayout(); l.inputBuses.getReference (1) = AudioChannelSet::stereo();
      check (r.p->setBusesLayout (l), "loop return-bus aan te zetten");
      r.set ("gate", 0); r.unity(); r.set ("blend", 100); r.set ("loop", 1);
      AudioBuffer<float> in (4, N); in.clear(); for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, gtr, 0, 0, N);
      for (int c = 2; c < 4; ++c) for (int i = 0; i < N; ++i) in.setSample (c, i, 0.1f * std::sin (0.05f * (float) i));
      auto o = r.run (in); const int L = r.p->getLatencySamples(); float e = 0;
      for (int i = L; i < N; ++i) e = jmax (e, std::abs (o.getSample (0, i) - in.getSample (2, i - L)));
      check (e < 1e-6f, "loop return komt door"); }

    struct S { const char* n; float mode, gain, eq; };
    for (auto s : { S { "classic", 0, 7, 0 }, S { "modern", 1, 7, 0 }, S { "classic_g0", 0, 0, 0 }, S { "classic_dimed", 0, 10, 16 }, S { "modern_dimed", 1, 10, 16 } })
    { Rig r; r.set ("mode", s.mode); r.set ("gain", s.gain); r.set ("low", s.eq); r.set ("grind", s.eq);
      auto o = r.run (gtr); dump ((String ("out_") + s.n + ".f32").toRawUTF8(), o);
      printf ("%-14s rms %.1f dB piek %.1f dB\n", s.n, db (o.getRMSLevel (0, 4800, N - 4800)), db (o.getMagnitude (0, 0, N))); }

    // Gate: ruis op -70 dB moet dicht, gitaar moet open
    { Rig r; AudioBuffer<float> in (1, 96000); Random q (1);
      for (int i = 0; i < 96000; ++i) in.setSample (0, i, 0.0004f * (q.nextFloat() * 2 - 1) + (i > 24000 && i < 48000 ? 0.1f * std::sin (0.02f * (float) i) : 0));
      r.set ("gate", 0); auto off = r.run (in); r.set ("gate", 4); auto on = r.run (in);
      printf ("ruis zonder gate %.1f dB, met gate %.1f dB\n", db (off.getRMSLevel (0, 72000, 20000)), db (on.getRMSLevel (0, 72000, 20000)));
      check (on.getRMSLevel (0, 72000, 20000) < 1e-4f, "gate sluit op ruis");
      check (std::abs (db (on.getRMSLevel (0, 30000, 15000)) - db (off.getRMSLevel (0, 30000, 15000))) < 0.1f, "gate open tijdens spelen"); }

    // Alle snelheden, blokgroottes en snelle automatisatie: eindig en begrensd
    bool fine = true; float worst = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int bs : { 1, 37, 512, 2048 })
    { Rig r; auto o = r.run (guitar (sr, 0.4), sr, bs); worst = jmax (worst, o.getMagnitude (0, o.getNumSamples()));
      for (int i = 0; i < o.getNumSamples(); ++i) fine &= std::isfinite (o.getSample (0, i)); }
    { Rig r; r.p->setRateAndBufferSizeDetails (48000, 64); r.p->prepareToPlay (48000, 64); Random q (2); MidiBuffer m; AudioBuffer<float> b (2, 64);
      for (int k = 0; k < 20000; ++k) { for (auto* pr : r.p->getParameters()) if (q.nextInt (8) == 0) pr->setValueNotifyingHost (q.nextFloat());
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 64; ++i) b.setSample (c, i, q.nextFloat() * 2 - 1);
        r.p->processBlock (b, m); worst = jmax (worst, b.getMagnitude (0, 64)); fine &= std::isfinite (b.getSample (0, 63)); } }
    check (fine && worst < 12, "stabiel, hoogste piek " + String (db (worst), 1) + " dB");

    // Stilte in = stilte uit
    { Rig r; r.set ("gate", 0); AudioBuffer<float> z (1, 48000); z.clear(); auto o = r.run (z);
      check (o.getMagnitude (0, 24000, 24000) < 1e-5f, "stilte blijft stil: " + String (db (o.getMagnitude (0, 24000, 24000)), 0)); }

    // EQ-uitslag: ruisspectrum bij verschillende standen
    { Random q (3); AudioBuffer<float> in (1, 480000); for (int i = 0; i < 480000; ++i) in.setSample (0, i, 0.1f * (q.nextFloat() * 2 - 1));
      auto go = [&in] (const char* id, float v, const char* f) { Rig r; r.flat(); if (id) r.set (id, v); dump (f, r.run (in)); };
      go (nullptr, 0, "eq_ref.f32"); go ("low", -16, "eq_low.f32"); go ("grind", -16, "eq_grind.f32"); go ("mid", -16, "eq_mid.f32"); go ("presence", -16, "eq_presence.f32"); go ("grind", 16, "eq_grindup.f32"); }
    // Aliasing: sinus op 4,1 kHz, modern vol open
    { Rig r; r.flat(); r.set ("mode", 1); r.set ("gain", 10); AudioBuffer<float> in (1, 96000);
      for (int i = 0; i < 96000; ++i) in.setSample (0, i, 0.2f * (float) std::sin (2 * 3.14159265358979 * 4100 * i / 48000)); dump ("alias.f32", r.run (in)); }
    // Snelheid
    { Rig r; auto t = Time::getMillisecondCounterHiRes(); r.run (gtr); printf ("CPU %.1f %% van realtime\n", (Time::getMillisecondCounterHiRes() - t) / 30); }
    // Opslaan en herladen
    { Rig a, b; a.set ("gain", 3.3f); a.set ("mode", 1); MemoryBlock mb; a.p->getStateInformation (mb); b.p->setStateInformation (mb.getData(), (int) mb.getSize());
      check (std::abs (b.p->apvts.getRawParameterValue ("gain")->load() - 3.3f) < 1e-3f && b.p->apvts.getRawParameterValue ("mode")->load() > 0.5f, "instellingen bewaard"); }

    { Rig r; std::unique_ptr<AudioProcessorEditor> e (r.p->createEditor());
      auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); File f = File::getCurrentWorkingDirectory().getChildFile ("ui.png");
      f.deleteFile(); FileOutputStream s (f); PNGImageFormat().writeImageToStream (img, s); }
    printf ("%d fouten\n", fails);
    return fails;
}
