<div align="center">

<img src="../assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 [Deutsch](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_DE.md) · 🇬🇧 [English](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/README.md) · 🇪🇸 [Español](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_ES.md) ·  🇫🇷 [Français](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_FR.md) · 🇮🇹 **Italiano** · 🇧🇷 [Português](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_PT.md) · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**Fa solo tutto sulla schermata Home della tua PS5.**<br>
Crea cartelle; caratteri, temi, musica, avatar e icone dei riquadri personalizzati,<br>sfondi statici e animati; riordina, rinomina e nascondi qualsiasi riquadro, e molto altro...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Clicca per vedere alcuni screenshot 📸</b></summary>
<br>
<div align="left">
<b>Layout della cartella "Griglia 2x2"</b>
<img src="../assets/screenshot004.png" alt="Layout della cartella Griglia 2x2">
<br>
<b>Layout della cartella "Griglia 3x3"</b>
<img src="../assets/screenshot005.png" alt="Layout della cartella Griglia 3x3">
<br>
<b>Layout della cartella "In evidenza"</b>
<img src="../assets/screenshot002.png" alt="Layout della cartella In evidenza">
<br>
<b>Layout della cartella "Pila"</b>
<img src="../assets/screenshot003.png" alt="Layout della cartella Pila">
<br>
<b>Vista Icone in una cartella aperta</b>
<img src="../assets/screenshot006.png" alt="Vista Icone in una cartella aperta">
<br>
<b>Vista Compatta in una cartella aperta</b>
<img src="../assets/screenshot007.png" alt="Vista Compatta in una cartella aperta">
<br>
<b>Vista Elenco in una cartella aperta</b>
<img src="../assets/screenshot008.png" alt="Vista Elenco in una cartella aperta">
<br>
<b>I riquadri di PS Store, PS+ e Hub di benvenuto aprono quello che vuoi</b>
<img src="../assets/screenshot001.png" alt="I riquadri di PS Store, PS+ e Hub di benvenuto aprono quello che vuoi">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Le tue modifiche alla schermata Home restano anche quando la PS5 non ha il jailbreak. Home Screen Manager le scrive nel database della console stessa, quindi sopravvivono ai riavvii. Alcune funzioni, come aprire le cartelle, funzionano solo se Home Screen Manager è caricato dopo il jailbreak, tramite autoload, un payload manager o il riquadro nella scheda Multimedia. Leggi la [Guida all'installazione](#installation-guide) per i dettagli. Per l'esperienza migliore apri il menu di HSM da un PC o telefono sulla stessa rete della PS5 all'indirizzo `http://<PS5-IP>:9797`.

<a name="home-screen-manager-features"></a>
## Funzioni di Home Screen Manager

**NON VIENE MAI ELIMINATO NULLA! VIENE FATTO UN BACKUP DI TUTTO! OGNI MODIFICA PUÒ ESSERE ANNULLATA!**

   - **[Guida all'installazione](#requirements)**
   - **[Crea le tue cartelle](#folders)**
   - **Rinomina qualsiasi riquadro**
   - **Nascondi qualsiasi riquadro**
   - **[Riordina riquadri e cartelle](#rearrange-tiles-and-folders)**
   - **Sposta riquadri tra le schede**
   - **Icone personalizzate su qualsiasi riquadro o cartella**
   - **Avvia qualsiasi gioco o app dal menu, da PC o telefono**
   - **[Riquadri di PS Store, PS+ e Hub di benvenuto personalizzati](#ps-store-ps-and-welcome-hub-tiles)**
   - **[Sfondi personalizzati su qualsiasi riquadro o cartella](#wallpapers)**
   - **[Sfondi animati](#animated-backgrounds)**
   - **[Immagine del profilo personalizzata (avatar)](#profile-pictures)**
   - **[Musica della schermata Home personalizzata](#home-screen-music)**
   - **[Carattere di sistema personalizzato](#system-font)**
   - **[Pulisci i nomi dei giochi](#clean-up-game-names)**
   - **[Autoload silenzioso](#start-up-options)**
   - **[Esporta e importa tutte le tue personalizzazioni](#export--import)**
   - **[App per PlayStation 5](#playstation-5-app)**
   - **Modalità chiara e scura**
   - **Menu in 7 lingue**


<a name="requirements"></a>
## Requisiti

- Una PS5 con jailbreak (provato sul firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) e/o [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` e/o **PPSA979797.zip** dalla pagina [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), da [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) o [Recomp Store](https://recompstore.com/game/SUB8268)


<a name="installation-guide"></a>
## Guida all'installazione

Ci sono 2 modi per installare Home Screen Manager. Per i risultati migliori usali entrambi, ma dovrai anche aggiornarli separatamente.

**Metodo 1:** avvia [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) sulla PlayStation 5 e aggiungi l'ultimo `HomeScreenManager.elf` dalla pagina [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases) in uno di questi modi:
   - **In Payload Manager:** vai in **Settings > Multiple Payload Sources > Manage Sources**, aggiungi [questo URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) e scaricalo da lì. Con questo metodo vengono trovati anche gli aggiornamenti.
   - **Telefono o PC:** sulla stessa rete della PS5 apri `http://<PS5-IP>:8084`, vai in **Get Payloads > Upload ELF Payload** e scegli il file sul tuo dispositivo.
   - **Unità USB:** copia il file nella cartella principale di un'unità exFAT o FAT32, in Payload Manager vai in **Settings > Scan USB Payloads**, poi in **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP o file manager:** copia il file dal tuo dispositivo in `/data/pldmgr/payloads/`.
   - Avvia **HomeScreenManager** da Payload Manager.
   - Il menu si apre nel browser della PS5 ed è raggiungibile anche da un PC o telefono sulla stessa rete della PS5 all'indirizzo `http://<PS5-IP>:9797`.
>  [!Note]
> Aggiungi HSM all'autoloader di Payload Manager così le sue funzioni sono sempre disponibili.
> - In Payload Manager vai in **Autoload > Add Item to Sequence** e scegli **HomeScreenManager**.
> - In Home Screen Manager apri le **Opzioni di avvio** e scegli **Silenzioso all'avvio da Autoload**.
> - Da quel momento HSM si avvia in silenzio in background. Il menu resta raggiungibile da un PC o telefono sulla stessa rete della PS5 all'indirizzo `http://<PS5-IP>:9797`, e il menu nel browser della PS5 resta raggiungibile avviando di nuovo HSM da Payload Manager o dal **riquadro nella scheda Multimedia**, come descritto nel **Metodo 2**.

**Metodo 2:** installa un riquadro nella scheda Multimedia della PS5
   - Scarica l'ultimo **PPSA97979.zip** dalla pagina [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), da [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) o [Recomp Store](https://recompstore.com/game/SUB8268)
   - Copia la **cartella PPSA97979** estratta in `/data/homebrew/` sulla PS5 tramite **FTP o file manager**.
   - Al termine, [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) la rileva e **installa un riquadro nella scheda Multimedia**
   - Seleziona il riquadro e Home Screen Manager viene caricato
   - Il menu si apre nel browser della PS5 ed è raggiungibile anche da un PC o telefono sulla stessa rete della PS5 all'indirizzo `http://<PS5-IP>:9797`.
>  [!IMPORTANT]
> Se usi solo il metodo 2, dovrai sempre avviare HSM a mano dopo il jailbreak per usarne le funzioni.

<a name="getting-started"></a>
## Primi passi

| Per... | Fai così |
|---|---|
| Nascondere un riquadro | Trovalo con la ricerca o i filtri delle schede, poi premi **Nascondi**. **Mostra** lo riporta. |
| Creare una cartella | Premi **Crea una nuova cartella**, dalle un nome, scegli scheda e colore, tocca i giochi e premi **Salva cartella**. |
| Rinominare un riquadro, o cambiarne immagine o sfondo | Premi **Modifica** accanto. |
| Avviare un gioco o un'app | Premi **Apri**. Funziona anche con quelli nascosti. |
| Vedere le modifiche | Le cose nascoste e le cartelle compaiono dopo aver aperto e chiuso un gioco qualsiasi, o dopo il riavvio. Nomi, immagini e sfondi compaiono dopo **Aggiorna ora la schermata Home**. |

<a name="the-menu"></a>
## Il menu

1. **Cartelle e riquadri**
2. **Opzioni di cartelle e riquadri**
3. **Riquadri di PS Store, PS+ e Hub di benvenuto**
4. **Sfondi**
5. **Sfondi animati**
6. **Immagini del profilo**
7. **Musica della schermata Home**
8. **Carattere di sistema**
9. **Pulisci i nomi dei giochi**
10. **Opzioni di avvio**
11. **Impostazioni di aggiornamento**
12. **Esporta e importa**
13. **Impostazioni avanzate**

L'elenco **Lingua** in alto, sotto il pulsante Modalità chiara, mostra il menu, le pagine delle cartelle e le notifiche sulla console in inglese, tedesco, francese, spagnolo, portoghese, italiano o turco. **Come la console** (predefinito) segue la lingua impostata sulla PS5; una lingua senza elenco viene mostrata in inglese. Il registro resta in inglese.

<a name="folders"></a>
## Cartelle

Una cartella è un riquadro nella scheda **Giochi** o **Multimedia**. Selezionandola si apre una pagina che somiglia alla Raccolta di giochi: scegli un gioco e si avvia.

- I giochi in una cartella vengono nascosti dalla schermata Home. Un gioco può stare in più cartelle e resta nascosto finché è in una di esse. Toglilo dalla sua ultima cartella e torna, a meno che non lo avessi nascosto prima.
- Dai un colore alla cartella (**Stile PS5** è una miscela fissa dei colori dell'anello di evidenziazione della PS5), o scegli il riquadro a scacchi per **nessun colore** (trasparente).
- Usa i giochi come immagine della cartella (cinque stili: Griglia 2×2, Griglia 3×3, Pila, In evidenza, Singola), o scegli una tua immagine e un tuo sfondo. Ogni immagine scelta apre prima una finestra di ritaglio e zoom.
- **Mostra giochi a caso sulla copertina della cartella**, **Colore a caso** e **Disposizione a caso** (nell'editor della cartella, per l'immagine automatica; ognuna si può spuntare da sola) cambiano la copertina ogni tanto: altri giochi della cartella, un altro dei dodici colori pieni, un'altra disposizione (Griglia 2×2, Griglia 3×3, Pila o In evidenza; non Singola). Cambiano quando la cartella viene aperta e quando parte un gioco, al massimo con la frequenza consentita da **Cambia ogni** (**Predefinito**: ogni volta, oppure da 5 a 120 minuti). Ogni gioco e ogni colore viene mostrato prima che uno ritorni, e il colore e la disposizione che hai scelto restano salvati per quando togli la spunta. La nuova copertina si vede quando la schermata home viene ridisegnata, per esempio quando torni da un gioco. Con una tua immagine, tutte e tre sono senza spunta e in grigio. Un gioco non più installato viene tolto dalla copertina da solo (all'avvio di Home Screen Manager e all'apertura della cartella), a caso o no.
- Anche le app web come Payload Manager possono stare nelle cartelle. Selezionandone una si apre la sua pagina.
- Se è in esecuzione un altro gioco, la pagina della cartella chiede prima di chiuderlo.
- La croce direzionale funziona nella pagina della cartella. All'apertura di una cartella il primo gioco è evidenziato, la croce sposta l'evidenziazione e X avvia il gioco evidenziato. Muovere il puntatore ridà il controllo al puntatore.
- La pagina della cartella mostra in alto l'immagine e il nome della cartella, una riga con il conteggio, il pulsante **Ordina per** e il menu **Vista** (**Icone** con le immagini, **Compatta** con immagine e titolo in una riga, o **Elenco** solo con i titoli) e accanto un menu per **Riquadri per riga** (Icone, da 5 a 10, predefinito 6) o **Colonne** (Compatta ed Elenco, da 1 a 3, predefinito 1); le tue scelte vengono ricordate. Sotto i giochi c'è il link **Modifica questa cartella in Home Screen Manager**. Ognuno si può disattivare nelle **Opzioni della cartella**. **Colore di evidenziazione**, nella riga di **Ordina per** della pagina della cartella, imposta il colore dell'evidenziazione intorno al gioco selezionato: **Stile PS5** (predefinito, l'anello in movimento usato dalla Raccolta di giochi della PS5 stessa), bianco, oro, blu PlayStation o uno dei colori delle cartelle.
- **Ordina per** è un menu a tendina: Nome, Usati di recente o Data di installazione, ciascuno ↑ o ↓, oppure **Personalizzato**, l'ordine impostato nell'editor della cartella (l'editor mostra prima i giochi della cartella, con ▲▼ per spostarli). Ordina per, Vista, Riquadri per riga / Colonne e Colore di evidenziazione sono salvati per ogni cartella separatamente, sulla console, quindi sono gli stessi sulla PS5 e sul telefono, e i backup li conservano. **Predefinito**, la prima scelta di ogni menu, torna alle impostazioni predefinite delle cartelle. Spostare i giochi con ▲▼ nell'editor mette la cartella su **Personalizzato** al salvataggio. **Usa questo colore anche come colore di sfondo all'interno di questa cartella** (sotto il colore nell'editor della cartella, non per Stile PS5 né senza colore) dà alla cartella aperta uno sfondo del colore della cartella, in modalità scura e chiara.
- Una cartella resta nella scheda in cui è stata creata. La scheda si sceglie alla creazione; la pagina di modifica non ha la scelta della scheda. Per avere una cartella nell'altra scheda, creane una nuova lì.
- Aggiungere un riquadro passa dal programma di installazione della console, che di solito impiega circa 10 secondi ma può arrivare a circa 100 secondi sui firmware più recenti. L'editor delle cartelle lo avvisa sopra i pulsanti, il menu mostra **Creazione cartella…** e attende, e Home Screen Manager continua a rispondere nel frattempo. Durante l'installazione la console riporta i giochi nascosti nelle cartelle; Home Screen Manager li nasconde di nuovo subito, uno per uno. La cartella nuova o modificata compare senza riavviare la schermata Home. Salvare una cartella senza cambiare nulla non fa niente e dice **Non è stato cambiato nulla**.
- La modifica di una cartella esistente (nome, colore, giochi, immagine) viene scritta direttamente nel database della schermata Home ogni volta che è possibile, e richiede pochi secondi. Creare una cartella, cambiarne lo sfondo, o una cartella il cui riquadro non si può aggiornare così, passano dal programma di installazione.

<a name="wallpapers"></a>
## Sfondi

Apri **Sfondi** per dare lo stesso sfondo a molti giochi in un colpo solo. Prima mostra cosa farà, fa una copia del database della schermata Home (`app.db.before-bulk`) prima di scrivere qualsiasi cosa, e alla fine riavvia da sé la schermata Home, con un messaggio e un contatore mentre lavora.

Scegli un'immagine (da un'unità USB, dal telefono o PC, o dalla cartella delle immagini). Home Screen Manager la ritaglia in 16:9 dal centro, mostra il risultato con avvisi se è piccola o non è 16:9, ed elenca ogni gioco con una casella e i pulsanti **Seleziona tutto** / **Deseleziona tutto**. L'elenco c'è appena apri la sezione, e all'inizio non è spuntato niente. Sono elencati anche app, cartelle e riquadri di sistema che possono avere uno sfondo. I giochi senza voce di sfondo nel database non possono averne uno e vengono saltati, e le cartelle non sono incluse. **Sovrascrivi gli sfondi che ho già impostato** è disattivato all'inizio, così il tuo lavoro non viene mai annullato per sbaglio.

L'immagine viene convertita una volta per ogni formato di file e il risultato viene condiviso tra i giochi (collegato quando l'unità lo consente, copiato altrimenti), così una raccolta grande richiede secondi o minuti, non ore. Il registro dice quanti file sono stati collegati e quanti copiati. Se la memoria della console è quasi piena, l'operazione si ferma da sola e ciò che è fatto resta. **Usa l'originale per tutti** rimette ogni sfondo originale, con lo stesso messaggio e contatore.

**Giochi senza voce di sfondo.** Sono nell'elenco normale come gli altri e ricevono anche loro la tua immagine quando li spunti: HSM riempie i loro spazi vuoti nel database della schermata Home, nel formato che usano gli altri riquadri nello stesso punto (il registro dice cosa ha trovato e scelto). Hanno la nota "gioco senza sfondo proprio", perché **Usa l'originale** non restituisce loro alcuno sfondo. I riquadri di sistema (Raccolta di giochi, Galleria multimediale e così via) non sono inclusi: la schermata Home non tiene uno sfondo che viene dato loro.

**Cartelle.** Le tue cartelle sono elencate come un gruppo a parte, non spuntate all'inizio (**Seleziona tutto** le include). Un'immagine va su ogni cartella spuntata, e tutte le cartelle vengono registrate con la console in una volta, quindi è veloce. **Sovrascrivi** e **Usa l'originale** funzionano anche per le cartelle.

**Riquadri di sistema.** PlayStation Plus, PlayStation Store, TV e video, Musica, Tutte le app, Hub di benvenuto, Raccolta di giochi, Galleria multimediale, Raccolta app, Share Play, Lettore disco, Disco non supportato e Riproduzione remota (13 riquadri) possono avere anche loro uno sfondo, uno alla volta (**Modifica** accanto al riquadro) o insieme agli altri. La console tiene questi sfondi come file in `/system_ex/vsh_asset`, quindi HSM vi scrive la sua immagine nello stesso tipo di file. La prima volta che un riquadro viene modificato, il suo file originale viene copiato in `/data/homescreenmanager/sysbg`, e **Usa l'originale** rimette quella copia byte per byte (**Usa l'originale per tutti** copre anche questi). La schermata Home mostra un nuovo sfondo dopo il riavvio, e una modifica a questi file può richiedere un riavvio della console su alcuni firmware.

**Sfondo predefinito.** Sotto **Sovrascrivi gli sfondi che ho già impostato** c'è un'opzione in più, **Cambia lo sfondo predefinito della PS5**. È il file di sfondo principale della console (`bg_hub_default.dds.zst`, accanto a quelli dei riquadri di sistema), l'immagine che mostrano tutti i giochi e le app senza uno sfondo proprio, anche quelli le cui voci HSM non può riempire. Spuntala e premi Applica per usare lì la tua immagine. Funziona come un riquadro di sistema: l'originale viene conservato, **Usa l'originale per i selezionati** (con l'opzione spuntata) o **Usa l'originale per tutti** lo rimette byte per byte, e la schermata Home può aver bisogno di un riavvio per mostrarlo. Compare solo se la console ha quel file.

**Immagini dei riquadri di sistema.** L'immagine di PlayStation Store, PlayStation Plus, Raccolta di giochi, Raccolta app, Galleria multimediale, Hub di benvenuto, TV e video, Musica e Tutte le app si può cambiare nell'editor come quella di un gioco (**Modifica** accanto al riquadro, solo lì, non nella modifica in blocco). Queste immagini sono file della console (`icon0.png` nella cartella del riquadro sotto `/system_ex/rnps/apps`, o sotto `/mnt/rnps/apps` sui firmware che tengono una copia attiva, usata per prima). La prima volta che un riquadro viene modificato, il suo file viene copiato in `/data/homescreenmanager/sysicon`, e **Usa l'originale per i selezionati** (con l'opzione spuntata) o **Usa l'originale per tutti** lo rimette byte per byte (**Usa l'originale per tutti** copre anche questi). La schermata Home mostra una nuova immagine dopo il riavvio.

<a name="animated-backgrounds"></a>
## Sfondi animati

**Sfondi animati** riproduce un video come sfondo della schermata home. È [LiveShell](https://github.com/ZiZc3/LiveShell) di ZiZc3, integrato in Home Screen Manager (solo le parti necessarie, con alcune modifiche, vedi `third_party/animated_backgrounds`), quindi non serve un payload separato.

- **Video.** Aggiungi fino a 20 video MP4 da massimo 300 MB ciascuno da un'unità USB della PS5 o dal tuo telefono o PC. Ogni video viene controllato quando lo aggiungi: fino a 1080p (1920x1080), H.264 fino al livello 4.2 o HEVC fino al livello 4.1, 8 bit 4:2:0, non frammentato e non troncato. Tutto il resto viene rifiutato con il motivo. Dopo un caricamento devono restare liberi almeno 2 GB sulla console. I video sono conservati in `/data/homescreenmanager/animated_backgrounds/video`. Una cartella `/data/LiveShell` del vero LiveShell non viene mai toccata.
- **Avvio.** Spunta **Mostra lo sfondo animato** per almeno un utente e premi **Applica e attiva lo sfondo**. All'avvio di Home Screen Manager, lo sfondo animato entra nella schermata home dopo il **Ritardo all'avvio** (Nessuno, da 1 a 10 secondi a secondi interi, oppure da 15 secondi a 5 minuti; 1 minuto di default). Viene consegnato al loader ELF sulla porta 9021, come un payload.
- **Utenti.** Ogni utente ha un riquadro. Togli la spunta da **Mostra lo sfondo animato** e quell'utente vede lo sfondo normale. Con il video a caso disattivato, ogni utente può avere il proprio video, che parte quando accede.
- **Video a caso** sceglie un video a caso all'avvio di Home Screen Manager e a ogni riavvio della schermata home (anche dopo la modalità riposo). Ogni utente riceve allora il video a caso.
- **Quando un video finisce:** riprodurlo di nuovo, il video successivo in ordine o il video successivo casuale (ogni video una volta prima che uno si ripeta).
- **Nascondi in Impostazioni** (attivo di default) lì mostra lo sfondo normale. **Nascondi mentre un gioco è aperto in background** tiene spento il video mentre un gioco è sospeso. Mentre giochi, il video si ferma sempre.
- **Audio del video** (da 0 a 100, 0 di default): a 0 suona la musica della tua schermata home. Sopra 0 un video con audio riproduce il proprio audio e la musica della schermata home si ferma mentre è in riproduzione.
- **Oscura** (da 0 a 80 %, 25 % di default) rende il video più scuro. **Vignettatura** (da 0 a 100 %, disattivata di default) ne scurisce i bordi.
- **Tipo di sfondo:** **Video** o **Zoom sugli sfondi dei giochi**. Con lo zoom non viene riprodotto alcun video: quando evidenzi un riquadro nella schermata Home, la sua immagine di sfondo (anche una impostata da Home Screen Manager) si ingrandisce e si rimpicciolisce lentamente, ancora e ancora. Un riquadro senza immagine di sfondo non fa lo zoom. **Profondità dello zoom** (da 5 a 30 %, 10 % di default) e **Velocità dello zoom** (da 1, la più lenta, a 10, la più veloce, 8 di default) si trovano nelle proprietà dello sfondo e cambiano subito mentre lo zoom è attivo. Gli utenti, il ritardo di avvio, le due opzioni Nascondi, oscura e vignettatura valgono anche per lo zoom.
- **Effetto Ken Burns** è un terzo tipo di sfondo: lo stesso zoom, e in più l'immagine si sposta in una direzione casuale per ogni riquadro evidenziato, mai tanto da mostrarne il bordo. **Distanza della panoramica** (da 50 a 100 %, 50 % di default) stabilisce quanto si sposta; **Velocità del movimento** stabilisce la velocità di panoramica e zoom (è la velocità dello zoom); la profondità dello zoom è in comune con lo zoom.
- **Il tuo sfondo per lo zoom e Ken Burns:** con **Usa questo effetto sugli sfondi dei tuoi giochi e app** l'effetto gira sull'immagine del riquadro evidenziato; con **Usa questo effetto sui tuoi sfondi caricati** gira su un'immagine tua, qualunque riquadro sia evidenziato, e parte subito (senza cambiare riquadro). Aggiungi fino a 20 sfondi con **Scegli dall'unità USB della PS5** o **Sfoglia questo dispositivo** (ritagliati in 16:9 come per gli sfondi in blocco, salvati a grandezza piena); ogni utente può avere il suo, oppure spunta **Usa uno sfondo casuale ogni**: a ogni avvio di Home Screen Manager e a ogni Applica, oppure, con un tempo scelto (da 5 a 120 minuti), anche al successivo avvio o chiusura di un gioco o apertura di una cartella una volta trascorso quel tempo. **Usa l'originale** riporta l'effetto sugli sfondi dei tuoi giochi e app; i tuoi sfondi restano nell'elenco (ognuno si rimuove con la sua ×).
- **Un effetto casuale ogni:** sceglie uno degli effetti (Ken Burns, video, zoom) a ogni avvio di Home Screen Manager e a ogni Applica, ognuno una volta prima di un nuovo giro e mai lo stesso due volte di seguito. Con un tempo impostato (da 5 a 120 minuti), il prossimo avvio di un gioco, chiusura di un gioco o apertura di una cartella dopo quel tempo porta un altro effetto. Con lo sfondo casuale attivo, un nuovo effetto porta anche un nuovo sfondo, e il suo tempo riparte da capo.
- **Proprietà dello sfondo** (audio del video, oscura e vignettatura) cambiano subito mentre il video è in riproduzione e si salvano da sole, senza pulsanti. Finché nessun video è in riproduzione, non si possono spostare.
- **Applica e attiva lo sfondo** attiva lo sfondo animato, o passa le impostazioni cambiate a quello in esecuzione senza riavviare la schermata home. **Disattiva lo sfondo** lo ferma e riavvia la schermata home una volta. Tutte le impostazioni restano, quindi **Applica e attiva lo sfondo** lo riattiva com'era.
- **Sicurezza.** Funziona all'interno della schermata home, il che lo rende la parte più rischiosa di Home Screen Manager. Se la schermata home si blocca due volte subito dopo il suo avvio, si ferma definitivamente e ricevi una notifica. Se il vero LiveShell è già in esecuzione, Home Screen Manager non avvia il suo e il menu lo dice. Il suo log dettagliato è `/data/homescreenmanager/animated_backgrounds/liveshell.log`. Il log di Home Screen Manager riceve solo poche righe.

<a name="ps-store-ps-and-welcome-hub-tiles"></a>
## Riquadri di PS Store, PS+ e Hub di benvenuto

Nella sezione **Riquadri di PS Store, PS+ e Hub di benvenuto**, i riquadri PlayStation Store, PlayStation Plus e Hub di benvenuto possono aprire qualcos'altro: un collegamento dall'elenco, uno che scrivi tu (una pagina web o un collegamento della console), o **Apri qualsiasi app o gioco installato sulla console**, che elenca ciò che è installato così il riquadro apre quello che scegli. Un'app che apre solo una pagina web (PS4Mount o ShadowMount+, per esempio) viene aperta al suo indirizzo. Il riquadro prende il nome di ciò che apre, e il menu mostra **Si apre come …** con quel nome. Premi **Applica** per applicarlo; la schermata Home si aggiorna da sola. In Cartelle e riquadri questi tre riquadri permettono di cambiare solo immagine e sfondo: il nome viene da questa sezione e non possono essere spostati in un'altra scheda. Un riquadro reindirizzato compare con il suo nome e ciò che apre, per esempio "PlayStation Plus (apre Trophies)".

- **Usa anche la sua immagine** (accanto all'elenco di app e giochi) mette sul riquadro anche l'immagine di quell'app o gioco. L'immagine viene scritta nel file d'immagine del riquadro, come la sostituiresti a mano, quindi la console non può rimettere la sua immagine durante un'installazione. L'immagine propria del riquadro viene conservata e torna quando il riquadro apre qualcos'altro o riprende il suo collegamento.
- **Pulisci lo sfondo del PlayStation Store**, **Pulisci lo sfondo di PlayStation Plus** e **Pulisci lo sfondo dell'Hub di benvenuto**: ogni riquadro ha la sua casella, che toglie il messaggio di accesso e il pulsante di accesso dalla schermata dietro quel riquadro. Funziona solo insieme a un collegamento: scegli un collegamento, spunta la casella e premi **Applica**. Togli la spunta e premi **Applica** per disattivarlo.
- **Mostra questo riquadro nella schermata Home** (PlayStation Plus e Benvenuto): una console che non ha mai effettuato l'accesso a PlayStation Network tiene nascosti questi due riquadri. Il riquadro viene mostrato solo insieme a un collegamento (Benvenuto: o con i widget, vedi sotto): scegliere un collegamento spunta la casella da sola, e tornare a nessun collegamento la toglie. **Applica** mostra poi il riquadro con il suo collegamento per ogni utente per cui la console lo ha. Un riquadro non viene mai aggiunto. Quando ogni utente ha già il riquadro dalla console stessa, non c'è la casella e il riquadro funziona come quello dello Store. Per togliere un riquadro mostrato, premi **Usa l'originale**, che rimette tutto. Un riquadro mostrato è in Cartelle e riquadri, nell'editor e in Sfondi come gli altri, senza pulsante **Nascondi**. Quando la console non ha un collegamento di avvio per il riquadro, la sezione dice solo **Questo riquadro non può essere mostrato sulla tua console** (con **Usa l'originale** se Home Screen Manager lo aveva mostrato prima).
- **Benvenuto** può essere usato in uno di due modi, non entrambi: il riquadro **Reindirizza il riquadro** (un collegamento e la pulizia, come sopra) o il riquadro **Widget dell'Hub di benvenuto (FW 10.00 e successivi)** con **Mostra i widget dell'Hub di benvenuto**, che mostra il riquadro con il contenuto dell'Hub di benvenuto. Scegliere un collegamento rende grigio il riquadro dei widget, e spuntare i widget rende grigio il riquadro del reindirizzamento. I widget richiedono un utente attivato e con l'accesso eseguito (vero o finto, vedi Attivazione dell'account offline); fino ad allora il riquadro è grigio. Un solo **Applica** e un solo **Usa l'originale** valgono per entrambi i riquadri. Finché i widget sono attivi, vengono scritti anche i valori che scrive il [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator), e i valori propri del riquadro tornano quando sono disattivati. Se la console cambia qualcosa di tutto ciò, Home Screen Manager lo riscrive e il log lo dice.

La prima volta che un riquadro viene modificato, ciò che conteneva viene salvato, e **Usa l'originale** (o Annulla tutto) rimette collegamento, nome, immagine e pulizia, anche se il riquadro non aveva alcun collegamento. Se la console ha riscritto il proprio collegamento mentre Home Screen Manager non era in esecuzione, Home Screen Manager rimette il tuo all'avvio successivo. Questo modifica il database della console stessa: se un riquadro non si apre più, usa l'originale. L'idea viene da [JailbreakStore]by maj0r (licenza MIT).

<a name="offline-account-activation"></a>
## Attivazione dell'account offline

Nelle **Impostazioni avanzate**, **Attivazione dell'account offline** ha un riquadro per utente, con l'immagine del profilo dell'utente (o la prima lettera del nome) e il nome:

- **Attiva l'account**: spuntata, mostra **ID account:** con l'ID che verrà scritto: quello dell'utente se ne ha uno, altrimenti uno ricavato dal nome dell'utente, come fa [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr). Si può cambiare (16 caratteri, 0-9 e a-f). **Attiva** scrive tre valori nel registro della console (il numero dell'account, il tipo e i flag). Alcuni giochi e app trattano poi l'utente come un profilo attivato. Una volta attivo, il riquadro mostra **Account attivo** con una spunta gialla, l'ID è grigio e il pulsante diventa **Disattiva**, che rimette i valori propri dell'utente. Un utente che la console ha attivato da sé è mostrato come attivo e lasciato com'è.
- **Accesso finto** fa ciò che fa l'accesso finto di ProsperoMgr, ma solo nei valori propri di quell'utente: i valori di accesso nel registro e i due file `config.dat` e `np/auth.dat` nella cartella dell'utente. Richiede l'account attivato, e dopo la console va riavviata. Ad accesso eseguito, il riquadro mostra **Accesso eseguito** e il pulsante diventa **Annulla l'accesso finto**, che rimette tutto. Finché l'utente ha l'accesso finto, **Disattiva** è grigio. Funziona con qualsiasi account attivo, anche con uno attivato fuori da Home Screen Manager.
- Una finestra dice cosa è stato fatto, e **Annulla tutto ciò che ho cambiato** toglie anche ogni attivazione e accesso finto.

Attivare un account utente cambia l'ID account, e i salvataggi dei giochi, soprattutto quelli PS4, potrebbero diventare inutilizzabili con il nuovo ID. Disattivare rimette l'ID originale, oppure uno strumento per salvataggi può riscriverli con il nuovo ID.

<a name="home-screen-music"></a>
## Musica della schermata Home

Riproduce un tuo brano sulla schermata Home. Nella sezione **Musica della schermata Home**, scegli un brano WAV o MP3 da un'unità USB o caricane uno dal dispositivo che stai usando (fino a 100 MB). Home Screen Manager lo converte da sé nel formato musicale della console (ATRAC9), quindi non devi creare un file `.at9`:

- l'intensità viene allineata automaticamente alla musica della console, e un cursore del **volume** (da circa -12 dB a +12 dB, predefinito 0) la sposta da lì. Cambiare il volume significa convertire di nuovo il brano;
- i brani più lunghi di 5 minuti vengono tagliati a 5 minuti, poi la musica si ripete (il limite è un numero, `MUSIC_MAX_SECONDS`, in `src/audioin.h`);
- i brani mono e stereo vengono usati così come sono; un brano con più canali viene mixato in stereo (gli altri altoparlanti restano muti);
- gli estremi vengono sfumati brevemente perché la ripetizione non faccia clic, un lettore **Anteprima** riproduce il brano scelto nel menu (se il browser può farlo), e il menu mostra nome, durata, se è stato tagliato e il livello scelto, con una barra di avanzamento e un pulsante **Annulla**;
- il risultato viene decodificato di nuovo e confrontato con il brano prima di sostituire qualsiasi cosa; se il controllo fallisce, se la console va in modalità di riposo durante l'operazione o se viene annullata, il file della console resta com'era.

Viene toccato solo `/system_ex/vsh_asset/bgm_home.at9`, nessun'altra musica o suono. La prima volta, il file della console viene copiato in `/data/homescreenmanager/music`, e **Usa la musica originale** (e **Annulla tutto ciò che ho cambiato**) lo rimette byte per byte. Se nel frattempo il file è stato cambiato da altro (un aggiornamento del firmware, un altro strumento), viene lasciato così e il menu te lo dice. Se un altro strumento, come Prospero Themes, ha cambiato la musica prima, l'"originale" che HSM conserva è il file di quello strumento; HSM non può saperlo. La nuova musica potrebbe suonare solo dopo il riavvio della schermata Home o della console. Un gioco o un'app con una musica propria riproduce quella quando lo evidenzi; la musica della schermata Home suona solo sui riquadri senza musica propria (è il comportamento della console e non ha impostazioni). Provato sul firmware 13.60; altre versioni possono differire.

<a name="system-font"></a>
## Carattere di sistema

Cambia il carattere con cui l'intera console disegna i testi, dalla sezione *Carattere di sistema* del menu.

- **Caratteri inclusi.** Sono inclusi dieci caratteri: Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War e Homoarakhn. Sono in ordine dalla A alla Z, e ognuno è mostrato nel proprio carattere.
- **Caratteri della console.** Sony System Font Italic e Sony System Font Typewriter compaiono nello stesso elenco quando tutti i loro file sono sulla console.
- **Il tuo carattere.** Aggiungi un file `.ttf` o `.otf` scegliendolo da un'unità USB della PS5 o caricandolo da questo dispositivo (il caricamento è nascosto nel browser della PS5). *Scarica una raccolta di caratteri* prende [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) dal repository di HSM su GitHub. I tuoi caratteri restano nell'elenco finché non li rimuovi.
- **Usare un carattere.** Scegli un carattere e premi *Usa questo carattere*. Il carattere in uso è evidenziato in oro con "Attualmente in uso". La schermata Home si aggiorna da sola dopo, o aspetta se "Fai più modifiche prima di aggiornare manualmente la schermata Home" è attivo.
- **Tornare indietro.** *Usa il carattere originale* rimette i caratteri della console. Anche *Annulla tutto ciò che ho cambiato* lo fa.
- **Sicurezza.**
  - Prima della prima modifica, HSM copia i quattro caratteri della console (SST-Light, -Roman, -Medium, -Bold) e non sovrascrive mai quelle copie.
  - I quattro nuovi file vengono scritti per intero con nomi temporanei e rinominati al loro posto solo quando sono tutti completi, quindi una scrittura non riuscita non cambia nulla.
  - L'unità dei caratteri è scrivibile solo in quel momento.
  - Dopo una modifica, HSM osserva la schermata Home per 30 secondi. Se continua a riavviarsi o non torna, i caratteri originali vengono rimessi automaticamente e il menu dice perché.
  - Se un aggiornamento di sistema ha già ripristinato i caratteri originali, le copie più vecchie non vengono rimesse sopra.
- **Limiti.** I caratteri forniti sono stati provati solo su una console impostata in inglese. Un carattere senza i caratteri che servono alla tua lingua può lasciare caratteri mancanti o non mostrare alcun testo; *Usa il carattere originale* lo risolve. I file dei caratteri possono pesare fino a 6 MB.
- **Licenze.** Solo Black Ops One e Shojumaru (SIL Open Font License 1.1) e Firecat (pubblico dominio) sono chiaramente liberi. Ciò che dice ogni file è in `third_party/fonts/NOTICE.txt`.

<a name="profile-pictures"></a>
## Immagini del profilo

La sezione **Immagini del profilo** cambia l'immagine di qualsiasi utente della console. Scegli l'utente, scegli un'immagine (caricala o prendila da un'unità USB), ritagliala quadrata e salva. Home Screen Manager scrive i quattro file `avatar` che la console tiene per l'immagine (da `avatar64.dds` a `avatar440.dds`) nella cartella di quell'utente sotto `/system_data/priv/cache/profile/`, e un `online.json` con il nome utente se manca (gli altri file d'immagine di quella cartella vengono solo copiati e rimessi da **Usa l'originale**, mai modificati). I file della console vengono conservati la prima volta; **Usa l'originale** li rimette esattamente, e **Annulla tutto** lo fa per ogni utente. La console mostra la nuova immagine quando torna la schermata Home (il tasto PlayStation in un gioco, chiudendo un gioco); anche un aggiornamento o un riavvio lo fanno. Per un utente con accesso a PSN, la console può sovrascrivere di nuovo l'immagine.

**Playlist di più immagini del profilo.** La parte bassa della sezione **Immagini del profilo** (**Playlist di più immagini del profilo**, con la stessa disposizione dell'immagine singola sopra) serve a questo: **Aggiungi alla lista** raccoglie fino a 12 immagini per un utente (un'immagine ritagliata entra subito nella lista; la × ne toglie una). Premi **Usa questa playlist** e, con due o più immagini nella lista, Home Screen Manager ne sceglie subito una a caso e da lì in poi ne scrive in silenzio un'altra (scelta a caso: ogni immagine della lista esce una volta prima che una si ripeta) all'avvio di Home Screen Manager e all'avvio di un gioco. La console mostra la nuova immagine quando torna la schermata Home: il tasto PlayStation nel gioco, o chiudendolo. Non serve un riavvio. **Smetti di usare questa lista e usa l'immagine originale** (o **Usa l'immagine originale** sopra) disattiva tutto, rimette l'immagine della console e tiene la lista.

<a name="clean-up-game-names"></a>
## Pulisci i nomi dei giochi

Apri **Pulisci i nomi dei giochi** per sistemare molti nomi in un colpo solo. Spunta le regole che vuoi: rimuovi &trade;, &reg; e &copy;, rimuovi le etichette di piattaforma come (PS4) e (PS5), pulisci gli spazi e **Correggi le maiuscole**. Aggiungi parole e frasi tue da rimuovere, come "Remastered", in qualsiasi lingua, o aggiungi uno dei suggerimenti con un tocco.

**Correggi le maiuscole** cambia i nomi tutti maiuscoli o tutti minuscoli, così GOD OF WAR diventa God of War. In un nome che ha entrambi corregge solo le parole di quattro o più maiuscole (RESIDENT EVIL requiem diventa Resident Evil Requiem); le parole maiuscole più corte come GTA o NBA non vengono toccate. Le parole piccole (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) restano minuscole, tranne come prima o ultima parola o subito dopo due punti o un trattino. I numeri romani restano maiuscoli, e le parole con cifre restano come sono scritte. È disattivato finché non lo spunti. In **Tieni il nome così com'è** elenchi le parole che devono mantenere le maiuscole che scrivi, come FIFA, NBA o inFAMOUS (i suggerimenti sono a un tocco, e puoi scrivere i tuoi); vince la grafia della tua lista. L'elenco mostra ogni nome che cambierebbe, il vecchio accanto al nuovo, con **Seleziona tutto** e **Deseleziona tutto**. Se due giochi finissero con lo stesso nome, ricevi un avviso e non vengono spuntati. I nomi che diventerebbero vuoti o più lunghi di 64 caratteri vengono saltati.

**Nomi che hai cambiato** elenca ogni gioco con il nome cambiato, con l'originale, un'etichetta che dice se il cambio l'ha fatto la pulizia o tu (a mano) e un pulsante **Usa l'originale** su ciascuno (quello torna sempre al nome della console). Nell'anteprima, un gioco che hai rinominato a mano prima mostra "Rinominato a mano prima", e resta spuntato così puoi togliere la spunta.

**Usa i nomi originali** annulla solo ciò che ha cambiato la pulizia. Se la pulizia aveva sistemato un nome che avevi dato a mano, riavrai il tuo nome. Spunta **Anche i nomi che ho cambiato a mano** accanto al pulsante per riportare ogni nome all'originale. Una riga sotto il pulsante dice quanti nomi rimetterà. Prima viene fatta una copia del database, e la schermata Home si riavvia da sola quando i nomi sono salvati.

Nomi, immagini e sfondi personalizzati restano al loro posto: quando la PS5 riscrive il nome di un gioco (lo fa quando avvii il gioco), Home Screen Manager rimette il tuo in un attimo.

<a name="start-up-options"></a>
## Opzioni di avvio

Le **Opzioni di avvio** decidono cosa fa Home Screen Manager all'avvio: se il menu si apre nel browser della PS5 o se gira solo in background. Scegli una delle tre opzioni. Il menu mostra una breve spiegazione sotto quella selezionata.

| Scelta | Cosa succede |
|---|---|
| **Apri il menu** | Il menu si apre nel browser della PS5 ogni volta che Home Screen Manager si avvia. |
| **Silenzioso all'avvio da Autoload** | Il primo avvio dopo l'accensione della PS5 (avviato da Autoload) funziona in silenzio in background. Avviare di nuovo Home Screen Manager da Payload Manager, o dal suo riquadro, apre il menu. |
| **Non aprire mai il menu** | Home Screen Manager funziona sempre in silenzio. Apri il menu da un telefono o PC all'indirizzo `http://<PS5-IP>:9797`, o nel browser della PS5 all'indirizzo `http://127.0.0.1:9797`. |

Sotto le tre scelte, la casella **Non mostrare la notifica all'avvio di Home Screen Manager** disattiva il messaggio "Home Screen Manager in esecuzione" che la PS5 mostra a ogni avvio, compreso quello con il jailbreak. Gli altri messaggi (come un avviso di aggiornamento) non cambiano.

**Silenzioso all'avvio da Autoload** è la scelta migliore se Home Screen Manager è nella tua lista Autoload. Cartelle, riquadri nascosti, nomi e immagini vengono comunque applicati a ogni avvio, quindi la console non deve aprire un browser ogni volta che si accende.

<a name="export--import"></a>
## Esporta e importa

Apri **Esporta e importa** nel menu per salvare in un unico file tutto ciò che gestisce Home Screen Manager: le tue cartelle (con immagini e sfondi), i riquadri che hai nascosto, nomi, immagini e sfondi personalizzati, l'ordine della schermata Home e le impostazioni. I tuoi giochi non sono inclusi.

- **Esporta su unità USB** scrive `HomeScreenManager-backup-<data>.zip` nella cartella principale di un'unità. **Scarica su questo telefono o PC** salva lì lo stesso file.
- **Importa** legge un backup da un'unità USB o dal telefono o PC, mostra cosa contiene e cambia qualcosa solo dopo la tua conferma. Le cartelle vengono aggiunte accanto a quelle che hai, i riquadri nascosti e nomi, immagini e sfondi personalizzati vengono ripristinati, e l'ordine e le impostazioni salvati vengono sostituiti da quelli del backup. I giochi non installati vengono saltati.
- La creazione delle cartelle usa il programma di installazione della console, quindi un'importazione può richiedere fino a circa 10 minuti a seconda del firmware. Il menu mostra un contatore e la cartella in corso, e alla fine la schermata Home si aggiorna da sola.

<a name="playstation-5-app"></a>
## App per PlayStation 5

La cartella `ps5app/` contiene una piccola app per PS5 (title ID PPSA97979) che avvia Home Screen Manager e ne apre il menu, così ha un suo riquadro sulla schermata Home. È un pacchetto sorgente: compilalo su Linux o WSL con `ps5app/build.sh` (vedi `ps5app/README.txt`). Per aggiornare l'app, compila e installa una nuova versione.

<a name="names-pictures-and-backgrounds"></a>
## Nomi, immagini e sfondi

Premi **Modifica** accanto a qualsiasi gioco, app o riquadro di sistema:

- **Nome:** scrivi un nuovo nome, fino a 64 caratteri.
- **Immagine:** scegli un'immagine. Spunta **Mantieni trasparenti le parti trasparenti** per tenere le zone trasparenti di un PNG. Altrimenti ricevono uno sfondo scuro.
- **Sfondo:** scegli un'immagine larga. Home Screen Manager la salva nella stessa dimensione e nello stesso formato dello sfondo del gioco, così la schermata Home la legge allo stesso modo. Il salvataggio richiede fino a 10 secondi.

Ogni parte ha un pulsante **Usa l'originale**. I file del gioco non vengono mai toccati: Home Screen Manager cambia solo ciò che mostra la schermata Home, e salva prima ogni originale.

<details>
<summary><b>Guida alle immagini</b></summary>

<br>

**Da dove vengono le immagini.** Home Screen Manager copia l'immagine che usa, quindi poi puoi scollegare l'unità.

- **Unità USB:** metti le immagini ovunque sull'unità (fino a quattro cartelle di profondità), poi premi **Scegli dall'unità USB della PS5**. Compaiono anche gli screenshot della PS5.
- **Telefono o PC:** apri il menu all'indirizzo `http://<PS5-IP>:9797` e usa il selettore di file.
- **FTP:** metti le immagini in `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formati | PNG, JPG, BMP, GIF, TGA (fino a 32 MB). Converti prima HEIC e WebP in JPG. |
| Icone | Quadrate, 512&times;512 o più. Le altre forme vengono ritagliate dal centro. |
| Sfondi | Larghi, 16:9, idealmente 3840&times;2160. Le altre forme vengono ritagliate dal centro. |
| Foto del telefono | Raddrizzate automaticamente. |
| GIF | Viene usato il primo fotogramma. I riquadri della schermata Home non possono riprodurre animazioni. |

</details>

<a name="rearrange-tiles-and-folders"></a>
## Riordina riquadri e cartelle

La PS5 ordina ogni scheda per uso più recente e non permette di riordinare a mano. L'elenco della schermata Home mostra i tuoi riquadri in quello stesso ordine e ti permette di impostarne uno tuo.

1. Usa le frecce **▲ / ▼** su un riquadro per spostarlo prima o dopo nella sua scheda (i riquadri nascosti restano in grigio in fondo).
2. Premi **Salva ordine**, poi **Aggiorna ora la schermata Home**.
3. **Ordine automatico** torna all'ordinamento per uso recente della PS5.

Siccome la PS5 riordina per uso recente, Home Screen Manager riapplica il tuo ordine ogni volta che è in esecuzione, quindi **aggiungilo ad Autoload** per mantenerlo. Tutto viene salvato ed è completamente reversibile.

<a name="keep-folders-first"></a>
## Tieni prima le cartelle

Attiva **Tieni prima le cartelle** (nelle **Opzioni di cartelle e riquadri**) e le tue cartelle restano ai primi posti della loro scheda, davanti a tutti i giochi e le app, anche dopo che hai giocato ad altro. Le cartelle si riordinano comunque tra loro: quella che apri passa in testa alle cartelle (se hai anche un ordine salvato, passa in testa un momento dopo, quando Home Screen Manager controlla di nuovo). Un gioco in esecuzione resta davanti alle cartelle finché non lo chiudi. Anche un gioco nascosto (per esempio uno dentro una cartella) resta visibile mentre è in esecuzione, così puoi chiuderlo dalla riga principale, e viene nascosto di nuovo dopo la chiusura (**Mostra un gioco in esecuzione** nelle **Opzioni per nascondere i riquadri** lo disattiva). Home Screen Manager mantiene tutto questo mentre è in esecuzione, quindi **aggiungilo ad Autoload**. Disattivalo e torna l'ordine della PS5. Premi **Aggiorna ora la schermata Home** (o apri e chiudi un gioco qualsiasi) per vedere una modifica.

**Altre app che cambiano la schermata Home.** App come PS4 Mount o ShadowMountPlus registrano di nuovo i giochi, e la console allora riordina i riquadri mentre lavorano: possono comparire cartelle nella scheda Multimedia e giochi nascosti per un momento. Home Screen Manager aspetta che l'altra app abbia finito (un riquadro di cartella mancante viene reinstallato solo dopo 45 secondi di assenza e con il database della schermata Home tranquillo da 30 secondi), poi rimette tutto a posto da solo. Non riavvia la schermata Home, quindi apri e chiudi un gioco o una cartella qualsiasi per ridisegnarla prima.

<a name="renamed-from-home-hider"></a>
## Prima si chiamava Home Hider

Questo progetto si chiamava **Home Hider**. Al primo avvio della versione rinominata, sposta la sua cartella dei dati da `/data/homehider` a `/data/homescreenmanager`: copia tutto (impostazioni, backup originale del database, immagini, registro), controlla ogni file e solo dopo rimuove la vecchia cartella. Se qualcosa va storto, continua a lavorare dalla vecchia cartella e lo dice nel registro. Le tue cartelle, i riquadri nascosti e le impostazioni di aggiornamento continuano a funzionare. Gli id dei riquadri delle cartelle (`HHFD…`) e i nomi interni del codice non sono cambiati. Una voce di Payload Manager o Autoload che dice ancora `HomeHider.elf` continua a funzionare e viene aggiornata sul posto.

<a name="updating"></a>
## Aggiornamenti

Home Screen Manager non si aggiorna da solo. **Impostazioni di aggiornamento** nel menu può controllare su GitHub (quando apri quella sezione, e all'avvio se l'interruttore di avvio è attivo) e mostra un avviso quando esiste una versione più recente. Per aggiornare, scarica la nuova versione da GitHub e caricala come hai caricato la prima (Payload Manager, o l'app di `ps5app/`).

<a name="undo"></a>
## Annullare

| Per annullare | Fai così |
|---|---|
| Un riquadro | **Mostra**, o **Modifica > Usa l'originale…** |
| Tutto ciò che hai nascosto | **Impostazioni avanzate > Mostra tutto ciò che ho nascosto** |
| Tutto ciò che ha cambiato Home Screen Manager | **Impostazioni avanzate > Annulla tutto ciò che ho cambiato**. Annulla cartelle, riquadri spostati, ordine, riquadri nascosti, immagini, sfondi e nomi, e lascia stare il resto del database |
| L'intero database (ultima risorsa) | **Impostazioni avanzate > Ripristina il backup originale**, poi riavvia la PS5. I giochi eliminati dopo il backup possono tornare come riquadri vuoti che solo Modalità provvisoria > Ricostruisci database rimuove |
| Senza il jailbreak | Modalità provvisoria > **Ricostruisci database** |

Il backup del database della schermata Home fatto al primo avvio è tenuto in `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Risoluzione dei problemi</b></summary>

<br>

| Problema | Soluzione |
|---|---|
| Una modifica non si vede | Cose nascoste e cartelle: apri e chiudi un gioco qualsiasi, o riavvia. Nomi, immagini e sfondi: **Aggiorna ora la schermata Home**. |
| Una cartella mostra "impossibile connettersi" | Home Screen Manager non è in esecuzione. Avvialo, o aggiungilo ad Autoload. |
| Un'app web in una cartella mostra "impossibile connettersi" | Il payload dietro (per esempio Payload Manager) non è in esecuzione. |
| Il menu si apre con l'Autoload | **Opzioni di avvio > Silenzioso all'avvio da Autoload**. |
| "Scegli dall'unità USB della PS5" non trova niente | Usa exFAT o FAT32, tieni le immagini entro quattro cartelle dalla principale e premi **Aggiorna**. |
| Uno sfondo "non può ancora essere scritto" | Quel gioco usa un formato di texture insolito. |
| "La porta 9797 è occupata" | Riavvia la PS5 e avvia di nuovo Home Screen Manager. |
| Qualsiasi altra cosa | **Impostazioni avanzate > Diagnostica** mostra un registro di ogni passaggio ed elenchi dei riquadri e delle cartelle che non sono giochi, e **Scarica il registro** lo salva come file di testo. Includilo quando apri una segnalazione. |

</details>

<details>
<summary><b>Domande</b></summary>

<br>

**Elimina qualcosa?** No. I giochi nascosti restano installati, e ogni valore originale viene salvato per poterlo rimettere.

**Le modifiche restano senza il jailbreak?** Sì. Solo un aggiornamento di sistema o Ricostruisci database possono annullarle, e Home Screen Manager le rimette la volta successiva che è in esecuzione.

**GIF o sfondi possono essere animati?** No. Le immagini dei riquadri e gli sfondi sono immagini fisse.

**Perché Raccolta di giochi e Raccolta app non si possono nascondere?** La schermata Home aggiunge da sé quei due riquadri.

**Posso usarlo dal telefono?** Sì. Apri `http://<PS5-IP>:9797` su qualsiasi dispositivo della stessa rete.

</details>

<a name="building-from-source"></a>
## Compilare dal codice sorgente

Vedi [BUILDING.md](../BUILDING.md) (in inglese). Spiega la compilazione per PS5, la suite di test sul computer (`make test`) e come funzionano le modifiche alla schermata Home.

<a name="credits"></a>
## Ringraziamenti

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) di Euphoric-Dev: sviluppatore dell'HomeHider originale su cui si basa questo progetto
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) di John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) di itsPLK
- Ricerche sulla schermata Home: [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) e la [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) e [stb](https://github.com/nothings/stb) (pubblico dominio)
- Musica della schermata Home: l'encoder ATRAC9 è un port in C di quello di [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) di Darkatek7 (GPL-3.0-or-later), a sua volta un port dell'encoder di [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), basato su [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) di Alex Barney (MIT). I file MP3 vengono letti con [minimp3](https://github.com/lieff/minimp3) di Lieff (CC0)
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) e [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) di notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) di ghost1372 (MIT) per i valori del riquadro Benvenuto
- Sfondi animati: [LiveShell](https://github.com/ZiZc3/LiveShell) di ZiZc3 (GPL-3.0), costruito con parti di [OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) di NikoBellikJR31 per aver mostrato che l'unità dei caratteri si può cambiare
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) di DeViL303 per la raccolta di caratteri

<a name="license"></a>
## Licenza

Copyright © 2026 lazyboy6791. Home Screen Manager è una versione modificata di [HomeHider](https://github.com/Euphoric-Dev/HomeHider) di Euphoric-Dev (GPL-3.0), cambiata e rinominata nel 2026.

Home Screen Manager è software libero sotto la **GNU General Public License v3.0** (vedi [LICENSE](../LICENSE)).

<div align="center">
<sub>Usalo a tuo rischio. Home Screen Manager cambia solo la disposizione della schermata Home, tiene dei backup e può annullare tutto ciò che fa.</sub>
</div>
