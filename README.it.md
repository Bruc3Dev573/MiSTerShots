# MiSTerShots

[English](README.md) | Italiano

Una galleria per gli screenshot del tuo MiSTer. Li sfogli con il pad, per core e per gioco, e li apri a schermo intero con i pixel originali e il timing video della loro console: su CRT, su HDMI o su entrambi.

![La galleria](docs/games.png)

- Funziona con il software MiSTer standard: non sostituisce nulla e non lascia niente attivo in sottofondo.
- I tuoi screenshot vengono solo letti, mai modificati.
- Sempre 15 kHz, su ogni uscita.

## Installazione

Servono un MiSTer (DE10-Nano) e un pad o una tastiera. La SDRAM non serve.

1. Scarica lo zip dalla pagina [Releases](../../releases).
2. Apri la cartella `Scripts` dello zip e copia i due elementi che contiene, `MiSTerShots.sh` e la cartella `MiSTerShots`, dentro la cartella `Scripts` della scheda SD. Il risultato è:

   ```text
   /media/fat/Scripts/MiSTerShots.sh
   /media/fat/Scripts/MiSTerShots/
   ```

3. Sul MiSTer apri **Scripts** e avvia **MiSTerShots**.

I tuoi altri script non vengono toccati. **Su Mac non trascinare l'intera cartella `Scripts` sulla scheda:** il Finder propone di *sostituire* quella che c'è già, e così cancelleresti i tuoi script.

Per aggiornare fai la stessa cosa e lascia che i file nuovi sostituiscano i vecchi. Il menu (Start) mostra la versione che hai: confrontala con la più recente nella pagina [Releases](../../releases).

## Fare screenshot che la galleria può mostrare

Durante un gioco premi **Shift sinistro + Win + Stamp**. Con Shift il MiSTer salva l'immagine *raw*, cioè i pixel esatti del core.

Senza Shift salva l'immagine già scalata per l'uscita video. Quei file non contengono più i pixel originali, quindi la galleria non li elenca.

## Come si usa

| Tasto (nomi SNES) | Galleria | Schermo intero |
|---|---|---|
| Croce | sceglie; tenuta premuta scorre | sinistra / destra: precedente / successivo |
| A | apre | ruota |
| B | torna indietro | torna indietro |
| L / R | core precedente / successivo; dentro un gioco, pagina | precedente / successivo |
| Y | ricerca | timing |
| Start | menu | mostra o nasconde le informazioni |

Nel menu trovi la ricerca (**Search**), gli screenshot recenti (**Recent screenshots**), l'elenco dei core (**Choose core**), l'ordinamento (**Sort**) e la chiusura (**Close**), che torna al menu del MiSTer. Il menu dice anche quanti screenshot sono stati esclusi e perché. Puoi uscire anche caricando un altro core.

Con la tastiera: frecce, Invio, Esc, Pag su e Pag giù. Per cercare basta scrivere. Tab apre il menu; a schermo intero Y apre il timing.

Se un tasto non fa quello che ti aspetti, apri il menu del MiSTer (F12) e usa **Define MiSTerShots buttons**.

| Un gioco | Schermo intero | Timing |
|---|---|---|
| ![Gli screenshot di un gioco](docs/shots.png) | ![Uno screenshot a schermo intero](docs/view.png) | ![La scelta del timing](docs/timing.png) |

| Ricerca | Menu | Ruotata con A |
|---|---|---|
| ![La ricerca per nome](docs/search.png) | ![Il menu, con gli screenshot esclusi](docs/menu.png) | ![Un'immagine girata di 90 gradi](docs/rotated.png) |

## CRT e HDMI

MiSTerShots segue il tuo `MiSTer.ini`: non c'è niente da impostare apposta.

**CRT.** L'uscita analogica riceve un segnale a 15 kHz costruito per ogni screenshot: le sue linee, la sua larghezza, la sua frequenza. Se l'immagine non è centrata, apri il menu del MiSTer (F12) e regola **CRT H offset** e **CRT V offset**. Spostano l'immagine fin dove lo permettono i bordi di quel segnale. Su HDMI non hanno effetto, perché lì l'immagine la posiziona lo scaler.

**HDMI.** Lo scaler del MiSTer ingrandisce l'immagine con i tuoi filtri abituali. **HDMI aspect** e **HDMI scale** sono nel menu del MiSTer (F12). I giochi delle console portatili mantengono le proporzioni del loro schermo, tutti gli altri sono in 4:3.

**Tutti e due insieme.** Ogni uscita mostra lo stesso screenshot nello stesso momento: il CRT direttamente, l'HDMI attraverso lo scaler. Con `vga_scaler=1` anche l'uscita analogica passa dallo scaler e non porta più il timing originale.

Il core non manda mai più di quello che un monitor a 15 kHz può reggere, qualunque sia lo screenshot.

## Che cosa può mostrare

Ogni screenshot raw si apre, qualunque sia la sua risoluzione.

| Screenshot | Risultato |
|---|---|
| Fino a 1180x576, anche con larghezze insolite (Street Fighter è 384x224, il modo largo di Street Fighter III 496x224) | Mostrato pixel per pixel, con le proporzioni dello schermo originale |
| Più grande, come 800x600 o 1024x768 | Mostrato intero ma rimpicciolito: un segnale a 15 kHz porta 576 linee. Il file non cambia |
| Immagini di PC e computer nate per i 31 kHz | Mostrate a 15 kHz, in interlacciato quando hanno più di 250 linee (300 a 50 Hz) |
| Giochi europei (PAL) | Mostrati a 50 Hz quando lo dicono le linee o il nome, come in `(Europe)`: SNES, Mega Drive, Mega CD, 32X, PlayStation, Saturn e N64. Per gli altri scegli **Generic 50 Hz** nell'elenco del timing |
| Fatto senza Shift | Escluso: i pixel originali non ci sono più |

## Ruotare l'immagine

I giochi arcade verticali possono essere salvati coricati su un lato. A schermo intero premi **A** per girare l'immagine di 90 gradi; premilo ancora per gli altri versi. La scelta resta salvata per quel gioco e i tuoi file non cambiano.

Su HDMI l'immagine sta dritta fra due bande nere. Un CRT normale non ha abbastanza linee per la maggior parte di queste immagini, quindi vengono mostrate interlacciate e possono sfarfallare. Se il tuo CRT è montato in verticale, lasciale come sono.

## Timing

**Di norma non serve toccarlo: lascia Auto.** Il timing è la forma del segnale video che una console mandava al televisore. Decide quanto è larga l'immagine su un CRT, dove si trova e quante volte al secondo viene disegnata. Su HDMI non vedrai differenze.

Un PNG contiene i pixel, non il segnale video. La galleria dice sempre da dove arriva il timing che stai vedendo:

| Scritta | Significato |
|---|---|
| measured | È scritto nel file che cosa stava inviando il core. Lo fanno solo alcune versioni modificate di MiSTer |
| from table | Valori noti per SNES, NES, Mega Drive, Mega CD, 32X, Master System, PC Engine, Neo Geo, PlayStation, CPS-3 e i giochi CPS-1 e CPS-2 più conosciuti |
| estimated | Ricavato dalle dimensioni e dalla regione dell'immagine: 60 Hz, oppure 50 Hz se è PAL |
| chosen | L'hai scelto tu |

Se sul tuo CRT un'immagine è troppo larga o troppo stretta, premi **Y** a schermo intero e scegli con su e giù. L'immagine cambia subito.

| Voce | Quando sceglierla |
|---|---|
| Auto | Sempre, a meno che qualcosa non sia sbagliato. Dice quale console ha scelto |
| Generic 60 Hz | Vuoi un normale segnale americano o giapponese |
| Generic 50 Hz | Il gioco è europeo (PAL) e Auto ha scelto 60 Hz |
| SNES / NES, Mega Drive, PC Engine, Neo Geo, CPS-1 / 2, CPS-3, PlayStation | Sai che il gioco viene da quella macchina |

Le console compaiono solo quando la galleria non può sapere da dove viene lo screenshot, come per quasi tutti gli arcade. Uno screenshot del Game Boy Advance o della SNES ha solo Auto e le due voci generiche: una console portatile aveva il suo schermo e non mandava alcun segnale al televisore.

Poi **Save it for** chiede per quali screenshot vale la scelta. Si cambia con sinistra e destra:

- **All SNES 512x224** (con il nome e la misura del tuo): tutti gli screenshot di quel core con quelle dimensioni.
- **This screenshot**: solo questo file.
- **Don't save**: solo per provare.

**A** conferma, **B** annulla.

Queste scelte e le rotazioni restano in `/media/fat/config/mistershots_timing.tsv`.

## Nomi dei giochi

Il core e il gioco vengono dalla cartella e dal nome che il MiSTer ha dato al file.

| Screenshot | Nome mostrato |
|---|---|
| Giochi su cartuccia | Il nome del file del gioco |
| Giochi su CD | Il nome del gioco, se fatti con MiSTer 20261203 o successivo; con le versioni precedenti sono raggruppati per data |
| Arcade | Il nome breve del gioco, come se fosse un core |
| File direttamente in `screenshots/` | Sotto **No core** |

Puoi rinominare un file per dargli un titolo. Lascia la data davanti: `20261229_213000-Il mio gioco.png`.

## Se qualcosa non va

| Problema | Che cosa fare |
|---|---|
| "No raw screenshots on the SD card" | Fanne uno con **Shift sinistro + Win + Stamp** |
| Mancano degli screenshot | Il menu (Start) dice quanti sono stati esclusi e perché. Vedi [Che cosa può mostrare](#che-cosa-può-mostrare) |
| Sul CRT i colori sono giusti ma l'immagine è troppo larga o stretta | Premi Y a schermo intero e scegli la console |
| L'immagine è coricata su un lato | Premi A a schermo intero |
| L'immagine sul CRT non è centrata | **CRT H offset** e **CRT V offset** nel menu del MiSTer (F12) |
| Torna al menu del MiSTer o non parte | Controlla che in `/media/fat/Scripts/MiSTerShots/` ci siano sia `mistershots` sia `MiSTerShots.rbf`. Il motivo è scritto in `/tmp/mistershots.log` finché non spegni |

## Rimozione

Elimina:

```text
/media/fat/Scripts/MiSTerShots.sh
/media/fat/Scripts/MiSTerShots/
/media/fat/config/mistershots_timing.tsv
/media/fat/config/MiSTerShots.CFG
```

Gli ultimi due esistono solo se hai cambiato un'impostazione.

## Che cosa è stato provato

L'uscita HDMI, su hardware reale e con il software MiSTer standard. L'uscita CRT è stata controllata solo in simulazione: **non ancora su un vero CRT**, né con CRT e HDMI collegati insieme. Le segnalazioni sono benvenute.

## Compilazione

I comandi per compilare e provare il progetto sono nella [guida inglese](README.md#build).

## Crediti

Il core deriva da [Groovy_MiSTer](https://github.com/psakhis/Groovy_MiSTer) di **psakhis** (commit `109908c`): l'uscita video che cambia timing al volo, la memoria dell'immagine, i moduli audio e LZ4 sono opera sua. Il primo commit di questo repository contiene i suoi file intatti, così ogni modifica fatta qui si può vedere.

Usa inoltre:

- Il framework [MiSTer](https://github.com/MiSTer-devel) (`fpga/sys`) e `ddram.sv` di Alexey Melnikov (sorgelig) e dei collaboratori, indicati in ogni file.
- `jtframe_resync` da [JTFRAME](https://github.com/jotego/jtframe) di Jose Tejada (jotego).
- I caratteri [Spleen](https://github.com/fcambus/spleen) di Frederic Cambus, BSD 2-Clause.
- [stb_image](https://github.com/nothings/stb) di Sean Barrett, pubblico dominio.

Grazie a tutti loro.

## Licenza

GNU General Public License versione 3, vedi [LICENSE](LICENSE). Alcuni dei file originali sono sotto la versione 2 o successive ([fpga/LICENSE](fpga/LICENSE)) e mantengono il proprio avviso.

Questo progetto non è affiliato a MiSTer-devel né a Groovy_MiSTer. Le immagini della guida sono screenshot di giochi che appartengono ai rispettivi proprietari; nessun gioco è incluso.
