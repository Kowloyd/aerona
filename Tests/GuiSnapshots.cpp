// Renders every page to PNG and drives the editor once: GuiSnapshots <output folder>
#include "../Source/Plugin/PluginEditor.h"
#include <cstdio>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; AeronaProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256);
    AeronaEditor ed (p); const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshots"); out.createDirectory();
    p.param (aerona::P::seqOn).setValueNotifyingHost (1); p.param (aerona::P::seqOut).setValueNotifyingHost (.5f); p.param (aerona::P::morphOn).setValueNotifyingHost (1); p.presets.setLocked (aerona::P::rdRich, true); p.param (aerona::P::rcAmt).setValueNotifyingHost (.9f);
    for (int i = 0; i < 16; ++i) { p.param (aerona::P::stepP (i, 1)).setValueNotifyingHost (.35f + .6f * (float) ((i * 5) % 8) / 8); p.param (aerona::P::stepP (i, 3)).setValueNotifyingHost (.5f + (float) ((i * 7) % 12 - 5) / 48); p.param (aerona::P::stepP (i, 6)).setValueNotifyingHost ((float) (i % 5) / 4); if (i % 5 == 3) p.param (aerona::P::stepP (i, 0)).setValueNotifyingHost (0); }
    p.audition = true; juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; int bad = 0;
    for (int pg = 0; pg < AeronaCanvas::N; ++pg)
    {
        ed.canvas.showPage (pg); for (int k = 0; k < 60; ++k) { p.processBlock (b, m); if (k % 6 == 0) for (auto* c : ed.canvas.getChildren()) if (auto* v = dynamic_cast<Page*> (c); v != nullptr && v->isVisible()) v->tick(); }
        const auto im = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f); juce::PNGImageFormat png; const auto f = out.getChildFile ("page" + juce::String (pg) + ".png"); f.deleteFile(); juce::FileOutputStream s (f); png.writeImageToStream (im, s);
        std::function<void (juce::Component*)> scan = [&] (juce::Component* c) { for (auto* k : c->getChildren()) { if (dynamic_cast<ParamUi*> (k) != nullptr && k->isVisible() && (k->getWidth() < 26 || k->getHeight() < 18 || ! c->getLocalBounds().contains (k->getBounds()))) { ++bad; std::printf ("page %d: control too small or outside its panel: %s %s\n", pg, dynamic_cast<ParamUi*> (k)->par().getName (40).toRawUTF8(), k->getBounds().toString().toRawUTF8()); } scan (k); } };
        for (auto* c : ed.canvas.getChildren()) if (dynamic_cast<Page*> (c) != nullptr && c->isVisible()) scan (c);
    }
    p.audition = false; std::printf ("%d pages, %d layout problems\n", AeronaCanvas::N, bad); return bad ? 1 : 0;
}
