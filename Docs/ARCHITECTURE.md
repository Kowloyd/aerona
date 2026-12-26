# Arhitektura

## Slojevi

    Plugin/      JUCE: busevi, MIDI, parametri, stanje projekta
    GUI/         dvanaest strana; samo čita telemetriju i piše parametre
    Presets/     fabrička banka i Random (čist C++), fajlovi i omiljeni (JUCE)
    Core/        AudioEngine, VoiceManager, Voice, RoutingMatrix, tabela parametara
    Engines/     Reed, Air, Morph
    Performance/ artikulacija, mehanika, lijeva ruka, akordi, štimovanje
    Modulation/  Sequencer/  Effects/  Utilities/

`aerona_core` nema nijedan JUCE ili sistemski header, pa se može ugraditi i drugdje. Ulaz je jedna funkcija: `AudioEngine::process()`.

## Tok signala

    MIDI -> keyswitch / split -> akordske tehnike, arp, sekvencer, lijeva ruka -> VoiceManager (16)
    Bellows -> pritisak, protok, smjer -> svaki glas
    Glas: REED + šum vazduha + proceduralni generatori
    RoutingMatrix -> komora (AIR) -> MORPH -> Filter > Saturation > Chorus > Delay > Reverb > Stereo -> zaštita izlaza

Rutiranje je skup pojačanja (`RoutingMatrix`), ne četiri odvojena koda. U INDEPENDENT režimu nema miješanja između engine-a. Svaki engine i mehanika mogu na Master FX, Direct ili zaseban Aux bus.

## Model jezička

Vrh slobodnog jezička kreće se skoro sinusno; zvuk nastaje prekidanjem protoka kroz prorez. Zato je po jezičku:

    y = a·sin(φ) + bias          izlaz ~ d/dφ sqrt(y² + soft²)

- Amplituda `a` raste logistički iznad praga pritiska i gasi se ispod njega: otud brzina oglašavanja, tamniji tihi tonovi i prirodan kraj.
- `soft` određuje opadanje parcijala (~e^(-n·soft)); njegova donja granica zavisi od visine tona i drži aliasing nisko bez oversamplinga.
- Račun u dvije suprotne faze razdvaja parne i neparne harmonike.
- Bliski jezičci se međusobno vuku po Kuramoto modelu, pa izbijanje prelazi u zaključavanje.

**Ograničenje:** ovo je fizički inspirisana aproksimacija. Ne rješava mehaniku fluida niti oblik stvarnog jezička. Preparirana harmonika je proceduralna transformacija, ne simulacija određenog predmeta.

## Tijelo i podešavanje prema stvarnom instrumentu

Jezičci su podešeni poređenjem sa snimljenim harmonikama (samo mjerenje; snimci nisu dio projekta): harmonici 5-9 ostaju unutar oko 5-15 dB od najjačeg, a ton dostiže pola jačine za oko 20 ms. `AccordionBody` dodaje zračenje kroz rešetku, četiri široka formanta po tipu i 14 malih nepravilnih modova. Svaki rang ima dva jezička, za guranje i za vučenje, sa sopstvenim greškama štima i boje. Visoki jezičci rade na 2x, niskima to ne treba.

## Kontrolna brzina i kvalitet

Modulacija se računa na 16/32/64 uzorka (High/Normal/Eco), dvostruko više iznad 60 kHz; pojačanja se linearno interpoliraju. Kvalitet mijenja i broj zrna i saturaciju (direktno / ADAA / ADAA + 2x).

## Sinhronizacija

Domaćini zaokružuju poziciju pjesme. Zato engine vodi sopstveni brojač taktova i samo ga usmjerava ka domaćinu na kraju svakog bloka; čitanje pozicije iz početka u svakom bloku duplira ili preskače korake na granici. Audio se siječe tačno na sljedećem okidu, pa vrijeme ne zavisi od kontrolne brzine. Generisane note imaju brži odziv jezička i unaprijed napunjenu komoru.

## Rikošet

Figura se računa iz pozicije pjesme, pa isti takt uvijek zvuči isto. Svaki udarac je potez mijeha: novi smjer, nagli pritisak i udar uglova. *Falling* koristi odnos 0,66 između dva odskoka. Dok rikošet radi, inercija mijeha se zaobilazi.

## Mehanika

Jedan događaj je lanac udara u različite materijale (`MechanicalNoise`): celuloid, poluga, ventil, jezičak, a pri puštanju opruga, koža i dva odskoka. Škripa je model lijepljenja i proklizavanja kojem brzinu daje mijeh. Bez pokreta nema zvuka: poslije zadnjeg tona izlaz je tačna nula.

## Zapremina mijeha

Mijeh ima položaj: guranje ga prazni, vučenje puni. Taj položaj pomjera formante tijela, pa i držan ton stalno mijenja boju. Na kraju hoda mijeh se sam okrene.

## Makroi

`applyMacros()` radi na kopiji parametara u audio niti. Sačuvane vrijednosti se ne mijenjaju.

## Audio nit

- Bez alokacije, zaključavanja i fajlova; test broji pozive `new`/`delete` tokom rada.
- Preset se upisuje parametar po parametar dok engine svira posljednji cjelovit skup, a zatim kratko utiša prelaz.
- Strukturne promjene (rutiranje, morph izvori, FFT, tip filtera) idu pod prelazom od nekoliko ms.
- Ako se ipak pojavi NaN, blok se utiša i engine resetuje.

## Latencija

Samo spektralni modul uvodi kašnjenje: 1024 / 2048 / 4096 uzoraka (do 50 / do 100 / iznad 100 kHz). Ostale putanje se tada poravnavaju, a vrijednost se prijavljuje domaćinu.

## Parametri i preseti

`Utilities/ParameterIDs.h` je jedini izvor istine: ime u tabeli je i trajni ID. Nove parametre samo dodajte; postojeće ne preimenujte. Fajl `.aerona` je JSON sa verzijom: nepoznati ID se preskače, nedostajući dobija početnu vrijednost, a vrijednost van opsega se ograničava. Master, kvalitet, sat i CC mape pripadaju sesiji i preseti ih ne diraju.

## Odluke koje vrijedi znati

- Specifikacija traži antracit, aluminijum i detalje klavijature. Prema posljednjoj želji interfejs je gotički i bez klavijature.
- Kad rade i arp i sekvencer, arp svira note, a sekvencer daje modulaciju.
- Globalna odredišta modulacije (filter, efekti) prate najnoviji glas; odredišta jezička i vazduha su po glasu.
- Izvođački modul nije četvrti engine: mijenja pritisak, oblik nota i postojeće engine-e.
- Kontrapunkt i nezavisne linije slijede iz nezavisnih glasova i ne postoje kao posebna kontrola.
