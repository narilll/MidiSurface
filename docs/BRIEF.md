# Universal MIDI Controller – Project Brief

## 1. Produktová vize

Vytvořit moderní multiplatformní aplikaci univerzálního MIDI kontroleru, která uživateli umožní navrhnout vlastní virtuální ovládací panel (MIDI surface) a následně jej používat k ovládání libovolného kompatibilního softwaru nebo hardwaru prostřednictvím standardního MIDI protokolu.

Uživatel si sám definuje rozmístění, velikost, vzhled, chování a MIDI mapování jednotlivých ovládacích prvků.

Inspirací jsou aplikace TouchOSC, MIDI Designer Pro a Knobbler. Na rozdíl od Knobbleru však aplikace nebude závislá na konkrétním DAW ani vyžadovat doprovodnou desktopovou aplikaci.

Hlavní konkurenční výhodou by měl být moderní design, intuitivní vizuální editor, flexibilita konfigurace a kvalitní responzivní rozhraní.

## 2. Cílové platformy

### Primární platformy
- iPadOS
- iOS
- macOS

### Budoucí platformy
- Windows
- Android

Aplikace musí být od začátku architektonicky připravena na multiplatformní provoz. Portování na další platformy nesmí vyžadovat zásadní přepis společného jádra.

Vývoj bude realizován primárně pomocí AI coding agentů. Vyšší náročnost implementace proto není zásadní překážkou při výběru technologie. Prioritou je kvalita, výkon, stabilita a dlouhodobá udržitelnost.

## 3. Preferovaný technologický stack

- **Framework:** JUCE 8
- **Programovací jazyk:** C++20
- **Build system:** CMake
- **GUI:** JUCE Components, vlastní LookAndFeel a grafické komponenty
- **Datový model:** JUCE ValueTree nebo vhodná alternativa
- **Serializace:** dokumentovaný JSON formát
- **MIDI komunikace:** JUCE MIDI API, případně nativní platformní adaptéry
- **Apple platformní integrace:** CoreMIDI, Objective-C++ podle potřeby
- **Verzování:** Git
- **Testování:** automatizované unit a integration testy

Technologický stack je preferovaný, nikoliv neměnný. Agent má ověřit jeho vhodnost, aktuální stav knihoven, licenční podmínky a případná technická omezení.

## 4. Základní produktové principy

- **Standalone:** aplikace funguje bez vlastního desktopového bridge.
- **Universal:** žádná závislost na konkrétním DAW nebo jiném softwaru.
- **Offline-first:** žádný povinný backend, cloud ani uživatelský účet.
- **Cross-platform:** maximální sdílení zdrojového kódu mezi platformami.
- **Low latency:** rychlá a předvídatelná odezva.
- **Multitouch:** současné ovládání více prvků.
- **WYSIWYG:** vizuální editor odpovídá výslednému kontroleru.
- **Responsive:** efektivní využití různých velikostí obrazovek.
- **Bidirectional:** odesílání i příjem MIDI zpráv.
- **Open format:** přenositelný a dokumentovaný formát projektů.
- **Extensible:** modulární architektura umožňující přidávat nové komponenty a MIDI funkce.

## 5. Hlavní režimy aplikace

### Edit Mode

Vizuální editor umožňující vytváření a konfiguraci vlastních MIDI surfaces.

Požadované schopnosti:

- Přidávání ovládacích prvků.
- Drag & drop.
- Změna velikosti a pozice.
- Nastavitelná mřížka a snapping.
- Výběr více prvků současně.
- Zarovnávání a distribuce prvků.
- Kopírování a duplikování.
- Seskupování prvků.
- Undo/redo.
- Konfigurace vzhledu.
- Konfigurace MIDI mapování.
- Vytváření více stránek a záložek.
- Náhled výsledného rozhraní.

### Performance Mode

Režim určený pro samotné ovládání.

Požadované schopnosti:

- Maximální využití plochy displeje.
- Zamknutí layoutu proti nechtěným úpravám.
- Multitouch.
- Nízká latence.
- Plynulé ovládání a animace.
- Vizuální zpětná vazba.
- Aktualizace hodnot na základě příchozího MIDI.
- Rychlé přepínání stránek a projektů.
- Ochrana před nechtěným opuštěním režimu během živého vystoupení.

## 6. Ovládací prvky

Architektura musí umožňovat snadné přidávání dalších typů komponent.

### Základní komponenty
- Rotary knob.
- Endless encoder.
- Vertical fader.
- Horizontal fader.
- Button.
- Toggle switch.
- XY pad.
- Drum pad.
- MIDI keyboard.

### Zobrazovací a organizační komponenty
- Value display.
- LED indicator.
- Meter.
- Text label.
- Divider.
- Group/container.
- Page/tab selector.

### Konfigurace komponent

Podle typu komponenty musí být možné nastavovat:

- Název a popisek.
- Pozici a velikost.
- Barvu a vizuální styl.
- Font a ikonu.
- Zobrazení aktuální hodnoty.
- Minimální a maximální hodnotu.
- Výchozí hodnotu.
- Citlivost ovládání.
- Inverzi hodnot.
- Lineární nebo nelineární křivku.
- Krokování hodnot.
- Absolutní nebo relativní ovládání.
- Momentary, toggle nebo trigger chování.
- MIDI mapování.
- Vstupní a výstupní MIDI port.

## 7. MIDI engine

MIDI engine musí být oddělený od grafického rozhraní a nezávislý na konkrétní platformě v maximální možné míře.

### Podporované MIDI zprávy
- Control Change (7bit).
- High-resolution Control Change (14bit).
- Note On / Note Off.
- Program Change.
- Pitch Bend.
- Channel Pressure.
- Polyphonic Aftertouch.
- NRPN.
- RPN.
- SysEx.
- MIDI transport a realtime zprávy podle potřeby.

### Pokročilé funkce
- MIDI Learn.
- Obousměrný MIDI feedback.
- Relativní režimy encoderů.
- Více MIDI zpráv z jednoho ovládacího prvku.
- Mapování rozsahů hodnot.
- Směrování na různé MIDI porty.
- Současné připojení více MIDI zařízení.
- Detekce připojení a odpojení zařízení.
- Automatické obnovení spojení, kde je možné.
- Prevence MIDI feedback loops.
- Efektivní zpracování rychlých změn hodnot.
- MIDI monitor pro diagnostiku.

MIDI 1.0 bude výchozím standardem. Architektura by neměla znemožňovat budoucí podporu MIDI 2.0.

## 8. MIDI konektivita

Aplikace má fungovat bez vlastního desktopového bridge a využívat standardní MIDI transporty a systémové možnosti jednotlivých platforem.

### Požadované transporty
- USB MIDI.
- Network MIDI / RTP-MIDI přes Wi-Fi nebo Ethernet.
- Bluetooth Low Energy MIDI.
- Virtual MIDI ports.
- USB IDAM mezi Apple mobilními zařízeními a Macem, pokud je podporováno.

Uživatel musí mít možnost vybírat dostupné MIDI vstupy a výstupy a přiřazovat je jednotlivým komponentám nebo celým projektům.

Agent musí ověřit skutečnou podporu jednotlivých transportů na každé platformě. Nelze automaticky předpokládat, že JUCE poskytuje všechny potřebné funkce bez doplnění nativních API.

Případná potřeba systémového nastavení, ovladače nebo existující síťové MIDI služby je akceptovatelná. Vývoj vlastního bridge není součástí projektu.

## 9. Responzivní a adaptivní layout

Aplikace musí být dobře použitelná na telefonu, tabletu i desktopu.

Podporovat by měla:

- Portrait a landscape orientaci.
- Různé velikosti a poměry stran displeje.
- Změnu velikosti desktopového okna.
- Dotykové ovládání.
- Ovládání myší a klávesnicí.
- High-DPI a Retina displeje.
- Minimální ergonomickou velikost ovládacích prvků.

Prověřit následující layout režimy:

**Fixed layout:** zachování přesného rozmístění a proporcí prvků.

**Responsive layout:** automatické přizpůsobení rozmístění dostupnému prostoru.

**Adaptive layout:** možnost definovat odlišné rozmístění pro telefon, tablet a desktop při zachování společného MIDI mapování.

Datový model komponent musí oddělovat jejich funkční identitu, MIDI konfiguraci, aktuální hodnotu a vizuální umístění.

## 10. Design a UX

Vizuální styl by měl připomínat moderní profesionální hudební hardware a software, nikoliv běžnou formulářovou aplikaci.

Požadované vlastnosti:

- Čisté a minimalistické rozhraní.
- Moderní dark mode.
- Vysoká čitelnost.
- Konzistentní design system.
- Plynulé animace.
- Přehledná vizualizace hodnot.
- Dobrá ergonomie při živém ovládání.
- Uživatelsky konfigurovatelné barvy.
- Vlastní vizuální témata.
- Maximální využití dostupného prostoru.

Detailní vizuální identita zatím není definována.

## 11. Projekty a ukládání dat

Každý MIDI surface bude samostatným projektem.

Projekt může obsahovat:

- Metadata.
- Stránky.
- Skupiny.
- Ovládací prvky.
- Layout konfigurace.
- MIDI mapování.
- Vizuální nastavení.
- Presety.
- Konfiguraci MIDI routingu.

Požadavky:

- Lokální ukládání.
- Automatické ukládání změn.
- Import a export projektů.
- Duplikování projektů.
- Sdílení prostřednictvím souborů.
- Dokumentovaný JSON formát.
- Verzování datového schématu.
- Migrace starších projektů.
- Oddělení trvalé konfigurace od runtime stavu.
- Možnost generovat projekty externími nástroji nebo AI.

## 12. Architektura

Navrhnout modulární architekturu s jasně definovanými odpovědnostmi.

Předpokládané moduly:

- Application Core.
- Project Model.
- Project Storage.
- Surface Editor.
- Surface Renderer.
- Layout Engine.
- Control Engine.
- Component Registry.
- MIDI Engine.
- MIDI Mapping Engine.
- MIDI Routing.
- Transport Adapters.
- Platform Abstraction.
- Theme and Design System.
- Diagnostics.
- Automated Tests.

Společné aplikační jádro nesmí být zbytečně závislé na platformně specifických funkcích.

Nové ovládací prvky by mělo být možné přidávat bez zásadních změn existujících modulů.

Zvláštní pozornost věnovat thread safety, oddělení MIDI komunikace od UI, správě stavu, výkonu a multitouch gestům.

## 13. Typické případy použití

- Ovládání Ableton Live, Logic Pro, Bitwig, REAPER nebo Cubase.
- Ovládání hardwarových syntezátorů.
- Ovládání efektových procesorů.
- Ovládání mixážních pultů.
- Ovládání VJ softwaru, například Resolume.
- Ovládání světelné techniky.
- Ovládání streamovacího softwaru s MIDI podporou.
- Ovládání libovolného dalšího zařízení nebo programu podporujícího standardní MIDI.

Aplikace nesmí být produktově ani technicky závislá na konkrétním cílovém softwaru.

## 14. Co není součástí projektu

- Vlastní desktopový bridge.
- Specifické integrace do DAW.
- Max for Live zařízení.
- VST/AU pluginy.
- Audio processing.
- Audio streaming.
- Cloudový backend.
- Povinná registrace.
- Marketplace.
- Předplatné.
- Automatické získávání názvů parametrů z konkrétního DAW.

OSC a další nemidi protokoly nejsou požadavkem první verze.

## 15. Vývoj a distribuce

První fáze vývoje bude probíhat na macOS a iPadOS, následně bude ověřena podpora iPhonu.

Preferovat:

- Lokální vývoj a testování.
- Bezplatný Apple účet během prototypování.
- Automatizovatelné build procesy.
- Reprodukovatelné sestavení.
- Minimum externích závislostí.
- Průběžné testování na reálných zařízeních.

Publikace na App Store bude řešena později. Architektura nesmí být závislá na konkrétním distribučním kanálu.

Ověřit aktuální licenční podmínky JUCE a Apple Developer Programu.

## 16. Doporučený postup vývoje

Před implementací komplexního editoru vytvořit technický proof of concept ověřující:

- Sestavení aplikace pro macOS, iPadOS a iOS.
- Detekci MIDI zařízení.
- USB MIDI komunikaci.
- Network MIDI komunikaci.
- Virtual MIDI.
- Bluetooth MIDI.
- Příjem a odesílání MIDI zpráv.
- Multitouch ovládání několika komponent současně.
- MIDI feedback.
- Latenci a stabilitu komunikace.
- Chování při odpojení a opětovném připojení zařízení.
- Chování aplikace při uspání a návratu do popředí.

Na základě výsledků navrhnout finální technickou architekturu a postup implementace.

## 17. Zadání pro specifikačního agenta

Na základě tohoto dokumentu připrav kompletní produktové a technické zadání pro následnou implementaci pomocí AI coding agentů.

Zatím neimplementuj samotnou aplikaci.

Nejprve analyzuj požadavky, ověř technologická rozhodnutí, identifikuj rizika, nejasnosti a případné konflikty. Pokud existuje více vhodných řešení, porovnej je a doporuč konkrétní variantu s odůvodněním.

Připrav následující dokumentaci:

- **PRD.md** – produktová specifikace.
- **ARCHITECTURE.md** – technická architektura.
- **DATA_MODEL.md** – datový model a JSON schéma.
- **MIDI_SPEC.md** – detailní specifikace MIDI enginu a transportů.
- **UI_UX_SPEC.md** – specifikace rozhraní a interakcí.
- **DESIGN_SYSTEM.md** – návrh design systému.
- **PLATFORM_SUPPORT.md** – podpora platforem a jejich omezení.
- **ROADMAP.md** – roadmapa a rozdělení vývoje do etap.
- **BACKLOG.md** – epics, user stories a implementační úkoly.
- **TESTING.md** – testovací strategie a akceptační kritéria.
- **AGENTS.md** – pravidla a instrukce pro AI coding agenty.
- **RISKS.md** – technická rizika a otevřené otázky.
- **README.md** – přehled projektu a navigace v dokumentaci.

Rozděl požadavky na MVP, první produkční verzi a budoucí rozšíření.

Každý implementační úkol musí mít jasný rozsah, závislosti a měřitelná akceptační kritéria.

Nepřidávej bez odůvodnění další produktové funkce. Zachovej princip jednoduchého, univerzálního, samostatného MIDI kontroleru.

Výsledná dokumentace musí být dostatečně detailní, aby podle ní mohl coding agent samostatně a postupně implementovat aplikaci bez nutnosti opakovaně rozhodovat o základní architektuře.
