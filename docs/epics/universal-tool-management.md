# Epic: CNC-ESP32 – Universal Tool Management & GPIO Expansion

## 1. Arenduse eesmärk

Luua CNC-ESP32 süsteemile universaalne tööriistade, töökoordinaatide, mõõteandurite ja lisaseadmete haldamise funktsionaalsus, mis ei sõltu otseselt CNC juhtplaadi võimekusest.

Esmased toetatud kontrollerid:

- GRBL
- Marlin

Tulevikus laiendatav:

- FluidNC
- grblHAL
- Muud G-code'i põhised kontrollerid

CNC-ESP32 jääb kõrgema taseme juhtimis- ja automaatikakihiks. Mootorite juhtimine, interpolatsioon ja liikumiste planeerimine jäävad CNC juhtplaadi ülesandeks.

---

## US-01 – Controller Abstraction Layer

**Prioriteet: P0**

Kasutajana soovin kasutada samu CNC-ESP32 funktsioone sõltumata sellest, milline juhtplaat minu masinat juhib.

### Arendusülesanded

- [ ] Luua kontrollerite ühine abstraktsioonikiht.
- [ ] Defineerida GRBL-i adapter.
- [ ] Defineerida Marlini adapter.
- [ ] Võimaldada kontrolleri käsitsi valimist ja võimalusel automaatset tuvastamist.
- [ ] Defineerida kontrollerite toetatud funktsioonid ehk capabilities.
- [ ] Luua ühised funktsioonid:
  - `getPosition()`
  - `getStatus()`
  - `setWorkZero()`
  - `moveTo()`
  - `moveRelative()`
  - `waitForIdle()`
  - `probe()`
  - `stopSpindle()`
  - `pause()`
  - `resume()`
  - `abort()`
- [ ] Eristada käsu vastuvõtmist ja füüsilise liikumise lõpetamist.
- [ ] Kohandada kasutajaliidest vastavalt kontrolleri võimekusele.

### Vastuvõtukriteerium

Sama kasutajaliidese funktsioon töötab nii GRBL-i kui ka Marlini puhul, kasutades vastavale kontrollerile sobivaid käske.

---

## US-02 – Work Coordinate Management

**Prioriteet: P0**

Kasutajana soovin määrata töödeldava detaili nullpunkti ning hallata töökoordinaate sõltumata CNC kontrollerist.

### Arendusülesanded

- [ ] Kuvada masina koordinaadid, kui kontroller neid võimaldab.
- [ ] Kuvada töökoordinaadid.
- [ ] Lisada funktsioonid:
  - Zero X
  - Zero Y
  - Zero Z
  - Zero All
  - Set Coordinate
  - Go to Work Zero
- [ ] Toetada GRBL-i G54–G59 koordinaatsüsteeme.
- [ ] Toetada GRBL-i G10 L2 ja G10 L20 käske.
- [ ] Toetada G92-põhist nullpunkti määramist.
- [ ] Võimaldada töökoordinaatide salvestamist CNC-ESP32 mällu.
- [ ] Võimaldada nimetatud tööalade loomist.
- [ ] Tuvastada olukorrad, kus salvestatud koordinaadid pole enam usaldusväärsed.
- [ ] Arvestada homing'u, reset'i ja kontrolleri taaskäivitamisega.

### Vastuvõtukriteerium

Kasutaja saab määrata detaili XYZ nullpunkti nii GRBL-i kui ka Marlini masinal ning kasutada seda töötlemisprogrammis.

---

## US-03 – Configurable GPIO Management

**Prioriteet: P0**

Kasutajana soovin kasutada ESP32 vabu GPIO-sid CNC masina täiendavate sisendite ja väljundite jaoks.

### Arendusülesanded

- [ ] Tuvastada ESP32 mudelil kasutatavad ja vabad GPIO-d.
- [ ] Välistada reserveeritud või sobimatud GPIO-d.
- [ ] Luua GPIO seadistamise kasutajaliides.
- [ ] Võimaldada GPIO-dele funktsioonide määramist.
- [ ] Toetada digitaalset sisendit.
- [ ] Toetada digitaalset väljundit.
- [ ] Toetada PWM-väljundit sobivatel GPIO-del.
- [ ] Toetada analoogsisendit sobivatel GPIO-del.
- [ ] Toetada NO/NC loogikat.
- [ ] Toetada pull-up ja pull-down seadistusi.
- [ ] Toetada signaali debounce'i ja filtreerimist.
- [ ] Defineerida väljundite ohutu algolek.
- [ ] Salvestada konfiguratsioon püsimällu.
- [ ] Lisada sisendite ja väljundite testimise vaade.

### Võimalikud GPIO funktsioonid

| Funktsioon | Tüüp |
|---|---|
| Tool Setter | Input |
| Touch Plate | Input |
| Tool Change Confirmation | Input |
| Tool Connected | Input |
| Tool ID | Input |
| Enclosure Status | Input |
| Tool Power | Output |
| PWM Enable | Output |
| Dust Extraction | Output |
| Air Assist | Output |
| Coolant | Output |
| Work Light | Output |
| Status Indicator | Output |

### Vastuvõtukriteerium

Kasutaja saab määrata vabale GPIO-le funktsiooni ja kontrollida selle töötamist ilma CNC-ESP32 lähtekoodi muutmata.

---

## US-04 – Universal Probing System

**Prioriteet: P0**

Kasutajana soovin kasutada mõõteandureid ka juhul, kui CNC juhtplaadil puudub sobiv PROBE sisend.

### Toetatud mõõtmisrežiimid

**Native Probe**

Andur on ühendatud CNC juhtplaadiga ning mõõtmiseks kasutatakse kontrolleri enda funktsionaalsust.

**External Probe**

Andur on ühendatud ESP32 GPIO-ga ning mõõtmisprotsessi juhib CNC-ESP32.

**Hybrid Probe**

ESP32 jälgib andurit ning vahendab sobitatud elektrilise signaali CNC juhtplaadile.

### Arendusülesanded

- [ ] Luua ühine mõõteanduri konfiguratsioon.
- [ ] Võimaldada mõõteanduri signaaliallika valimist.
- [ ] Toetada kontrolleri native probing'u käske.
- [ ] Realiseerida ESP32 GPIO-põhine mõõtmine.
- [ ] Realiseerida sammhaaval mõõtmine kontrolleritele, millel puudub native probing.
- [ ] Võimaldada mitme täpsusastmega mõõtmist.
- [ ] Võimaldada mõõtmiskiiruse seadistamist.
- [ ] Võimaldada maksimaalse mõõtmisteekonna seadistamist.
- [ ] Kontrollida anduri algolekut enne mõõtmist.
- [ ] Kontrollida kontakti vabanemist tagasitõmbamisel.
- [ ] Katkestada mõõtmine sidevea või andurivea korral.
- [ ] Salvestada mõõtmistulemus.
- [ ] Lisada mõõtmise korratavuse test.

### Sammhaaval mõõtmise näidis

| Etapp | Sammu suurus |
|---|---:|
| Esmane mõõtmine | 0,5 mm |
| Täpsustatud mõõtmine | 0,05 mm |
| Lõplik mõõtmine | 0,01 mm |

Sammu suurused peavad olema seadistatavad ja vastama anduri mehaanilisele liikumisvarule.

### Vastuvõtukriteerium

CNC-ESP32 suudab määrata kontaktpunkti nii CNC juhtplaadi enda mõõteanduri kui ka ESP32 külge ühendatud anduri abil. Mõõtmisviga ei tohi põhjustada kontrollimatut edasiliikumist.

---

## US-05 – Movable Touch Plate

**Prioriteet: P0**

Kasutajana soovin määrata detaili Z-nullpunkti olemasoleva liigutatava puuteplaadi abil.

### Arendusülesanded

- [ ] Võimaldada puuteplaadi paksuse seadistamist.
- [ ] Võimaldada mõõtmiskiiruse seadistamist.
- [ ] Võimaldada mõõtmisulatuse seadistamist.
- [ ] Lisada Probe Z funktsioon.
- [ ] Arvestada puuteplaadi paksust nullpunkti määramisel.
- [ ] Tõsta tööriist pärast edukat mõõtmist ohutule kõrgusele.
- [ ] Kuvada kasutajale mõõtmistulemus.
- [ ] Toetada nii Native Probe kui ka External Probe režiimi.

### Vastuvõtukriteerium

Kasutaja asetab puuteplaadi detailile, käivitab mõõtmise ning CNC-ESP32 määrab automaatselt detaili Z-nullpunkti.

---

## US-06 – Fixed Tool Length Setter

**Prioriteet: P1**

Kasutajana soovin pärast freesitera vahetamist automaatselt taastada õige tööriista Z-koordinaadi, ilma detaili nullpunkti uuesti mõõtmata.

### Riistvara

- Püsivalt CNC tööpingile kinnitatud mõõteandur.
- Mehaaniliselt liikuv kontaktplaat.
- Mikrolüliti või muu sobiv kontaktandur.
- Tagastusvedru.
- Mehaaniline liikumisvaru pärast kontakti.
- Tolmukaitse.
- Võimalusel NC-ühendus.
- Ei vaja krokodillklambri ühendamist freesiteraga.

### Arendusülesanded

- [ ] Defineerida mõõteanduri asukoht.
- [ ] Defineerida ohutu lähenemispositsioon.
- [ ] Defineerida maksimaalne mõõtmisteekond.
- [ ] Lisada Calibrate Tool Setter funktsioon.
- [ ] Salvestada referentstööriista mõõtmistulemus.
- [ ] Lisada Measure Tool funktsioon.
- [ ] Arvutada tööriistade pikkuste erinevus.
- [ ] Rakendada vastava kontrolleri jaoks sobiv Z-korrektsioon.
- [ ] Säilitada detaili algne füüsiline nullpunkt.
- [ ] Võimaldada anduri ümberkalibreerimist.
- [ ] Kontrollida kalibreeringu kehtivust pärast koordinaatsüsteemi muutmist.

### Vastuvõtukriteerium

Pärast freesitera vahetamist mõõdab CNC-ESP32 uut tööriista fikseeritud anduril ning säilitab detaili algse Z-nullpunkti.

---

## US-07 – Tool Library

**Prioriteet: P1**

Kasutajana soovin hallata kõiki CNC masinal kasutatavaid tööriistu ühes andmebaasis.

### Toetatud tööriistatüübid

- Frees
- Dioodlaser
- Joonistuspliiats
- Lõikenuga
- Mõõtesond
- Kaamera
- 3D-printimispea
- Kasutaja defineeritud tööriist

### Tööriistaprofiili andmed

- [ ] Unikaalne ID.
- [ ] G-code'i tööriistanumber.
- [ ] Nimetus.
- [ ] Tööriista tüüp.
- [ ] Kirjeldus ja pilt.
- [ ] Läbimõõt.
- [ ] Lõikepikkus.
- [ ] Lõikeservade arv.
- [ ] XYZ nihe.
- [ ] Kalibreerimise meetod.
- [ ] Kalibreerimise olek.
- [ ] Toitepinge.
- [ ] Toite juhtimise väljund.
- [ ] Juhtsignaali tüüp.
- [ ] PWM konfiguratsioon.
- [ ] Vajalikud lisaseadmed.
- [ ] Materjalipõhised töötlemisparameetrid.
- [ ] Tööriistavahetuse makro.
- [ ] Tööriista kasutusajalugu.

### Vastuvõtukriteerium

Kasutaja saab luua, muuta, salvestada ja valida erinevat tüüpi tööriistu ning siduda need CNC-ESP32 funktsioonidega.

---

## US-08 – Semi-Automatic Tool Change

**Prioriteet: P1**

Kasutajana soovin töödelda mitme tööriistaga G-code'i faili ka CNC masinal, millel puudub automaatne tööriistavahetus.

### Arendusülesanded

- [ ] Tuvastada G-code'ist T-käsud.
- [ ] Tuvastada M6 tööriistavahetuse käsud.
- [ ] Arvestada erinevate postprotsessorite tööriistavahetuse süntaksiga.
- [ ] Kuvada programmis kasutatavate tööriistade nimekiri.
- [ ] Kontrollida tööriistade olemasolu enne programmi käivitamist.
- [ ] Peatada G-code'i edastamine tööriistavahetuse ajal.
- [ ] Oodata eelnevate liikumiste tegelikku lõppemist.
- [ ] Peatada spindel või laser.
- [ ] Liikuda ohutusse tööriistavahetuse positsiooni.
- [ ] Käivitada tööriista toite väljalülitamise protseduur.
- [ ] Kuvada kasutajale vajaliku tööriista informatsioon.
- [ ] Oodata kasutaja kinnitust.
- [ ] Käivitada tööriistale vastav kalibreerimisprotseduur.
- [ ] Taastada vajalikud G-code'i modaalsed olekud.
- [ ] Jätkata töötlemist õigest kohast.
- [ ] Võimaldada tööriistavahetuse katkestamist.

### Vastuvõtukriteerium

FreeCADis GRBL postprotsessoriga genereeritud mitme tööriistaga fail on töödeldav Marlini ja GRBL-i masinatel, kasutades CNC-ESP32 poolautomaatset tööriistavahetust.

---

## US-09 – Safe Tool Power Management

**Prioriteet: P1**

Kasutajana soovin vahetada elektrilisi tööriistu ilma CNC masinat tervikuna välja lülitamata ning ilma tööriista pingestatud pistikusse ühendamata.

### Arendusülesanded

- [ ] Defineerida tööriista toite juhtimiseks GPIO funktsioon.
- [ ] Toetada sobivaid väliseid releesid ja elektroonilisi toitelüliteid.
- [ ] Võimaldada tööriista toite käsitsi juhtimist.
- [ ] Võimaldada tööriista toite automaatset juhtimist.
- [ ] Realiseerida PWM- ja ENABLE-signaalide blokeerimine.
- [ ] Vältida tööriista parasiittoidet juhtsignaalide kaudu.
- [ ] Tagada väljundite väljalülitatud algolek ESP32 käivitamisel.
- [ ] Kontrollida võimalusel tegelikku väljundpinget.
- [ ] Oodata jääkpinge langemist enne tööriistavahetuse lubamist.
- [ ] Võimaldada pistiku lukustuse tuvastamist.
- [ ] Välistada automaatne tööriista käivitumine pärast reset'i või sidekatkestust.
- [ ] Lisada kasutajaliidesesse tööriista elektrilise oleku indikaator.

### Tööriista olekud

| Olek | Kirjeldus |
|---|---|
| DISABLED | Toide ja juhtsignaalid välja lülitatud |
| DISCHARGING | Oodatakse jääkpinge langemist |
| SAFE_TO_CHANGE | Pingevaba olek kinnitatud |
| DETECTING | Ühendatud tööriista tuvastamine |
| POWERED | Tööriist pingestatud, käivitamine blokeeritud |
| CALIBRATING | Tööriista kalibreerimine |
| ARMED | Tööriistale on antud käivitamisluba |
| RUNNING | Tööriist töötab |
| FAULT | Tuvastatud viga |

### Vastuvõtukriteerium

Dioodlaseri või muu elektrilise tööriista saab vahetada ilma tööriistapistiku pingestatud kontaktideta. Tööriist ei tohi ühendamisel ega toite taastamisel iseeneslikult käivituda.

---

## US-10 – Automatic Tool Identification

**Prioriteet: P2**

Kasutajana soovin, et CNC-ESP32 tuvastaks automaatselt masinaga ühendatud tööriista.

### Võimalikud tehnoloogiad

- Takistipõhine identifitseerimine.
- Magnetid ja Halli andurid.
- 1-Wire identifitseerimiskiip.
- RFID/NFC.
- Tööriista mikrokontroller.

### Arendusülesanded

- [ ] Luua tööriista identifitseerimise abstraktsioon.
- [ ] Siduda füüsiline ID tööriistaprofiiliga.
- [ ] Tuvastada tundmatu tööriist.
- [ ] Kontrollida tööriista vastavust G-code'i nõuetele.
- [ ] Takistada vale tööriista automaatset pingestamist.
- [ ] Kontrollida tööriista elektrilist konfiguratsiooni.
- [ ] Kuvada tuvastatud tööriist kasutajaliideses.
- [ ] Võimaldada uue tööriista registreerimist.

### Vastuvõtukriteerium

Tööriista ühendamisel tuvastab CNC-ESP32 selle profiili ja valmistab ette sobiva kalibreerimisprotseduuri. Tööriista ID ei asenda elektrilist ega riistvaralist ohutuskontrolli.

---

## US-11 – Laser Tool Support

**Prioriteet: P1**

Kasutajana soovin kasutada sama CNC masinat nii freesimiseks kui ka dioodlaseriga töötlemiseks.

### Arendusülesanded

- [ ] Defineerida laseri tööriistaprofiil.
- [ ] Salvestada laseri toitepinge.
- [ ] Defineerida PWM-signaali parameetrid.
- [ ] Defineerida laseri maksimaalne lubatud võimsus.
- [ ] Salvestada fookuskaugus.
- [ ] Salvestada laseri XYZ nihe.
- [ ] Võimaldada käsitsi fokusseerimist.
- [ ] Võimaldada automaatset fokusseerimist kõrgusanduri abil.
- [ ] Siduda laseriga Air Assist.
- [ ] Siduda laseriga suitsueemaldus.
- [ ] Arvestada kontrolleri laserirežiimiga.
- [ ] Kontrollida laseri ja freesimise režiimide ühilduvust.
- [ ] Toetada sõltumatu riistvaralise blokeeringu oleku jälgimist.
- [ ] Välistada laseri aktiveerimine tööriistavahetuse ajal.

### Vastuvõtukriteerium

Kasutaja saab vahetada freesi dioodlaseri vastu ning kasutada sama CNC-ESP32 keskkonda laseri seadistamiseks ja tööprogrammi käivitamiseks.

---

## US-12 – Auxiliary Device Management

**Prioriteet: P2**

Kasutajana soovin juhtida CNC masina lisaseadmeid CNC-ESP32 kaudu ka siis, kui CNC juhtplaadil puuduvad vajalikud väljundid.

### Arendusülesanded

- [ ] Tolmuimeja juhtimine.
- [ ] Suitsueemalduse juhtimine.
- [ ] Air Assist juhtimine.
- [ ] Jahutuse juhtimine.
- [ ] Töövalgustuse juhtimine.
- [ ] Olekuindikaatorite juhtimine.
- [ ] Kasutaja defineeritud lisaseadmed.
- [ ] Käivitus- ja väljalülitusviivitused.
- [ ] Seadmete sõltuvused tööriistaprofiilist.
- [ ] G-code'i käskude sidumine lisaseadmetega.
- [ ] Lisaseadmete käsitsi juhtimine.
- [ ] Veaolukorra käitumise seadistamine.

### Vastuvõtukriteerium

Tööriistaprofiili või G-code'i käsu põhjal aktiveerib CNC-ESP32 automaatselt vajalikud lisaseadmed.

---

## US-13 – Event and Macro System

**Prioriteet: P2**

Kasutajana soovin defineerida automaatseid tegevusi ilma CNC-ESP32 lähtekoodi muutmata.

### Sündmused

- `onJobStart`
- `onJobEnd`
- `onJobPause`
- `onJobResume`
- `onToolChange`
- `onToolConnected`
- `onToolDisconnected`
- `onProbeTriggered`
- `onSpindleStart`
- `onSpindleStop`
- `onGPIOChanged`
- `onControllerDisconnected`
- `onError`

### Võimalikud tegevused

- [ ] G-code'i saatmine.
- [ ] GPIO oleku muutmine.
- [ ] PWM väärtuse muutmine.
- [ ] Kasutaja kinnituse küsimine.
- [ ] Teavituse kuvamine.
- [ ] Mõõtmisprotseduuri käivitamine.
- [ ] Tingimuste kontrollimine.
- [ ] Viivituse lisamine.
- [ ] Teise makro käivitamine.
- [ ] Tegevuste katkestamine vea korral.
- [ ] Makrode testimine.
- [ ] Piirata makrode ligipääsu ohutuskriitilistele funktsioonidele.

### Vastuvõtukriteerium

Kasutaja saab luua sündmuspõhiseid automaatseid tööprotsesse ilma firmware'i ümber kompileerimata.

---

## US-14 – CNC-ESP32 Expansion Board

**Prioriteet: P3**

Projekteerida universaalne riistvaraline laiendusplaat CNC-ESP32 funktsionaalsuse kasutamiseks.

### Planeeritavad funktsioonid

- [ ] Kaitstud digitaalsisendid.
- [ ] Optiliselt isoleeritud sisendid.
- [ ] Kaitstud digitaalväljundid.
- [ ] Tööriistade lülitatavad toiteväljundid.
- [ ] PWM-signaalide puhvrid.
- [ ] PWM-signaalide blokeerimine.
- [ ] Tööriista identifitseerimise liides.
- [ ] Tööriista mõõteanduri liides.
- [ ] Voolumõõtmine.
- [ ] Pingemõõtmine.
- [ ] Ülekoormuskaitse.
- [ ] Pehme käivitus.
- [ ] Jääkpingete kontrollitud maandamine.
- [ ] Väliste releede ja kontaktorite juhtimine.
- [ ] Riistvaralise ohutusahela liides.
- [ ] Täiendavad I²C laiendusvõimalused.
- [ ] Universaalse tööriistapistiku standard.

### Vastuvõtukriteerium

Laiendusplaat võimaldab lisada olemasolevale CNC masinale tööriistade, andurite ja lisaseadmete haldamise ilma masina põhilist juhtplaati välja vahetamata.

---

## Üldised ohutusnõuded

- [ ] CNC-ESP32 ei asenda riistvaralist hädaseiskamist.
- [ ] Laseril peab olema sõltumatu riistvaraline blokeering.
- [ ] ESP32 käivitumisel peavad ohtlikud väljundid jääma väljalülitatuks.
- [ ] Sidekatkestus ei tohi põhjustada tööriista käivitumist.
- [ ] Ohutu olek peab olema defineeritud igale väljundile.
- [ ] Mõõtmisprotsessidel peab olema maksimaalne liikumisulatus.
- [ ] Tööriistavahetus peab toimuma seisva spindliga.
- [ ] Elektriline tööriistavahetus peab toimuma pingevabalt.
- [ ] Kalibreerimata tööriistaga ei tohi automaatselt töötlemist jätkata.
- [ ] Koordinaatide usaldusväärsuse kadumisel tuleb töötlemine katkestada.
- [ ] Kasutajaliides peab eristama käsitud ja tegelikult kinnitatud olekuid.

---

## Arenduse etapid

### Etapp 1 – MVP: koordinaadid ja mõõtmine

- US-01 – Controller Abstraction Layer
- US-02 – Work Coordinate Management
- US-03 – Configurable GPIO Management
- US-04 – Universal Probing System
- US-05 – Movable Touch Plate

### Etapp 2 – Tööriistade haldamine

- US-06 – Fixed Tool Length Setter
- US-07 – Tool Library
- US-08 – Semi-Automatic Tool Change

### Etapp 3 – Multifunktsionaalne CNC

- US-09 – Safe Tool Power Management
- US-11 – Laser Tool Support
- US-12 – Auxiliary Device Management

### Etapp 4 – Automaatika

- US-10 – Automatic Tool Identification
- US-13 – Event and Macro System

### Etapp 5 – Riistvaraline toode

- US-14 – CNC-ESP32 Expansion Board
- Universaalne tööriistaliides
- Automaatse tööriistavahetuse edasine arendus

---

## Lõppeesmärk

Muuta CNC-ESP32 tavalisest G-code'i saatjast universaalseks CNC masina funktsionaalsuse laiendajaks, mis võimaldab ka odavatel kodukasutajate CNC masinatel kasutada professionaalsemate seadmete tööriistahalduse, mõõtmise ja automaatika võimalusi.

Olemasolev CNC juhtplaat vastutab liikumise eest.

CNC-ESP32 vastutab tööprotsessi eest.

---

## Architectural Decisions

### 1. Target Board Profiles & GPIO Constraints (US-03)

US-03 supports multiple ESP32 board profiles with explicit pin reservation rules and future I²C GPIO expander readiness (e.g. PCF8574 / MCP23017):

- **AI-Thinker ESP32-CAM**:
  - Reserved: `GPIO1`/`GPIO3` (UART0 controller link), `GPIO2`/`GPIO14`/`GPIO15` (1-bit `SD_MMC`), `GPIO0` (boot strap + camera XCLK), `GPIO16` (PSRAM CS — unsafe when PSRAM is active).
  - Usable header pins: `GPIO13` (free general-purpose I/O), `GPIO12` (MTDI boot-strap — must remain LOW at boot), `GPIO4` (shared with onboard Flash LED transistor).
  - Status LED: `GPIO33` (active-LOW onboard red LED).
- **ESP32 DevKit** & **ESP32-S3**: expose dedicated GPIO, PWM (`LEDC`), ADC, and I²C pins without camera/PSRAM conflicts.

### 2. Flash Headroom Discipline

The `min_spiffs.csv` partition table provides ~1.9 MB (`0x1E0000`) per OTA slot with ~397 KB remaining headroom. New firmware subsystems (`ControllerAdapter`, `GpioManager`, `ProbeEngine`, etc.) must be built as compact, pure C++11 modules under `src/` that compile and test under `[env:native]`, while UI assets, board profiles, tool libraries, and macros remain static/persisted on SD (`www/` and `/esp32-cnc/`).

### 3. Dual Dev-Simulator Strategy

Both `dev/mock-marlin.mjs` and `dev/mock-grbl.mjs` are maintained in parallel behind a live controller switcher in `dev/mock-server.mjs` (`POST /api/controller`, `CNC_MOCK_CONTROLLER`, `--controller=grbl|marlin`) so all UI, probing, and job workflows can be verified against both controller dialects without hardware.
