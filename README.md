# AERONA

Hibridni sintisajzer inspirisan harmonikom. C++20 i JUCE 8, bez semplova i bez tuđih DSP biblioteka.
Formati: VST3 i Standalone (Windows, macOS, Linux) i AU (macOS).

## Šta je provjereno, a šta nije

| Platforma | Stanje |
|---|---|
| Linux x64, VST3 + Standalone | Kompajlirano (GCC 13) i testirano. VST3 je učitan u test-domaćinu; Standalone se pokreće |
| Windows x64 | Konfigurisano, **nije kompajlirano ni testirano** |
| macOS Universal (VST3, AU, Standalone) | Konfigurisano, **nije kompajlirano ni testirano** |
| Logic Pro, Ableton, FL Studio i drugi DAW-ovi | **Nije testirano** |

## Najlakši put do Windows i macOS verzije

1. Napravite prazan repozitorijum na GitHub-u i ubacite sadržaj ovog foldera.
2. Otvorite **Actions**, izaberite **Build AERONA**, pa **Run workflow** i sistem (ili *all*).
3. Kad se završi, preuzmite `AERONA-Windows`, `AERONA-macOS` ili `AERONA-Linux`.

Build se ne pokreće sam na push, samo ručno.

## Izgradnja na svom računaru

Potrebno: CMake 3.22+, Git i kompajler. JUCE 8.0.9 se preuzima sam. Za postojeću kopiju dodajte `-DAERONA_JUCE_PATH=/putanja/JUCE`.

**Windows 10/11** (Visual Studio 2022, "Desktop development with C++")

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

**macOS 11+** (Xcode 14+)

    cmake -B build -G Xcode
    cmake --build build --config Release

**Linux**

    sudo apt install g++ cmake git libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev
    cmake -B build && cmake --build build --parallel

Gotovi fajlovi su u `build/AERONA_artefacts/Release/`.

## Instalacija

| Sistem | VST3 | AU |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3\` | |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` | `~/Library/Audio/Plug-Ins/Components/` |
| Linux | `~/.vst3/` | |

Kopirajte cijeli `AERONA.vst3` (to je folder) i ponovo skenirajte plugine. Nepotpisan plugin na macOS-u:
`xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/AERONA.vst3`.

## Prvi koraci

- Interfejs nema klavijaturu: svirate MIDI klavijaturom ili iz DAW-a. Dugme **Audition** drži akord dok ga pritiskate.
- **Mijeh** na glavnoj strani: gore/dolje je pritisak, lijevo/desno protok. Pritisak mijenja boju i odziv jezička, ne samo jačinu.
- Za pedalu ili breath kontroler izaberite Bellows Mode → **MIDI** (CC2 i CC11 su već povezani, odvojeno podesivi na strani Air).
- Desni klik na kontrolu: MIDI learn, zaključavanje prije Random-a ili povratak na početnu vrijednost.
- Korisnički preseti: `%APPDATA%\AERONA\Presets`, `~/Library/Audio/Presets/AERONA`, `~/.config/AERONA/Presets`.

## Šta je drugačije od običnog sinta

Zvuk prave jezičci, vazduh, mijeh, drvo i mehanika. Nema supersaw sloja, a nijedan preset ne koristi distorziju (*Saturation* na strani Effects je isključen).

| Strana | Najvažnije |
|---|---|
| Main | Četiri makroa: **Breath**, **Mechanism**, **Strange**, **Space**. Na nuli je preset tačno kako je sačuvan |
| Bellows | **Ricochet**: Triple, Quadruple, Quintuple, Falling (lopta koja odskače), Rising, Changing. Prati tempo; svaki udarac mijenja smjer mijeha i kuca uglovima (*Knock*) |
| Mechanics | Tasteri, poluge, ventili, jastučići, škripa, nabori, uglovi, dah, klopotanje, registar, udarac po kutiji. *Pitch* i *Key Track* ih štimuju, *Send* šalje u odjek, a *Granulate the Mechanism* pravi teksture od njih |
| Extended | Half Key, Key Fall, Scoop, Stuck Reeds, Overtones, do četiri harmonikaša (*Players*), Swarm, Evolve, Bones, Relic, Tape |
| Perform | Artikulacije, promjena registara, musette, lijeva ruka, akordi, štimovanje |

Za teksturu od same mehanike: Morph uključen, *Source* = **Mechanics**, *Routing* = **Parallel**.

## Preseti

72 preseta, po 12 u grupi: Textures, Cinematic, Mechanics & Bellows, Rhythm, Extended, Accordions. Uz njih 24 izvođačke konfiguracije.

## Arpeđator

Prati poziciju pjesme: svaki korak zvuči tačno jednom, bez obzira na veličinu bafera. Akord odsviran malo poslije takta još dobija svoj prvi korak.
Ima devet režima, euklidske ritmove (*Pulses* / *Cycle* / *Rotate*), *Chance*, *Ratchet*, *Mutate*, *Accent* i *Latch*. *Ghosts* na pauzama svira samo tastere i ventile, a *Strokes* okreće mijeh na note.
Sa *Clock: Host* tempo daje DAW; u Standalone verziji važi *Tempo* sa iste strane.

## Testovi

    ctest --test-dir build -C Release --output-on-failure

| Program | Pokriva |
|---|---|
| DSPTests | tri engine-a, sva rutiranja, štimovanje, aliasing, mijeh, granular, spektar, efekti, 44.1–192 kHz, klikovi, NaN, zabrana alokacije u audio niti |
| VoiceTests | alokacija i krađa glasova, sustain, mono/unison/glide, svi izvori i odredišta modulacije, arp, sekvencer, lijeva ruka, artikulacije, mehanika, sinhronizacija sa domaćinom |
| ParameterTests | tabela parametara, sva 72 preseta, 24 izvođačke konfiguracije, Random |
| PresetTests | stanje projekta, format preseta, kompatibilnost, latencija |
| HostTests | gotov VST3 u minimalnom domaćinu |
| GuiSnapshots | slike svih dvanaest strana i provjera rasporeda |

## Licence

- JUCE 8 je pod AGPLv3 **ili** komercijalnom licencom. Za prodaju plugina bez objavljivanja koda potrebna je JUCE licenca: <https://juce.com/get-juce/>.
- Fontovi Grenze i Grenze Gotisch: SIL Open Font License (`Resources/OFL-*.txt`).
- VST je zaštitni znak kompanije Steinberg.

Tehnički opis: [Docs/ARCHITECTURE.md](Docs/ARCHITECTURE.md).
