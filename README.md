# Matrice Magica

Una matrice LED 8x8 comandata dal telefono. Un ESP-01 (ESP8266, 1MB) crea la propria rete WiFi e serve un sito da cui scrivere parole, disegnare, mostrare immagini fantasy e avviare animazioni. Non serve internet.

## Cosa sa fare

- Scritte scorrevoli fino a 64 caratteri, lettere accentate comprese.
- Disegno in diretta toccando una griglia 8x8 sul telefono.
- Immagini: drago, spada, cuore, fantasma, teschio, corona, castello, pozione.
- Animazioni: cuore che batte, fuoco, pioggia di stelle, drago che vola, esplosione magica, fantasma che cammina.
- Regolazione di velocità, luminosità, rotazione e specchio.
- Ultima impostazione salvata e ripristinata alla riaccensione.
- Stato della batteria sul sito e avviso sulla matrice.
- Aggiornamento del firmware via WiFi.

## Componenti

| Componente | Note |
|---|---|
| ESP-01 (ESP8266, 1MB) | funziona fino a 3,6 V |
| Matrice 8x8 con MAX7219 | pin VCC, GND, DIN, CS, CLK |
| Batteria Li-ion / LiPo 3,7 V | |
| Modulo di ricarica TP4056 USB-C | versione con protezione (B+, B−, OUT+, OUT−) |
| Diodo 1N4001 | caduta di circa 0,8 V |
| Condensatore elettrolitico 220 µF 10 V | |
| Interruttore | sul positivo della batteria |
| Adattatore USB per ESP-01 | solo per il primo caricamento |

## Schema

![Schema dei collegamenti](docs/circuito.png)

Versione vettoriale: [docs/circuito.svg](docs/circuito.svg).

| ESP-01 | Collegato a |
|---|---|
| VCC, CH_PD | batteria, dopo il diodo |
| GND | GND comune |
| GPIO2 | DIN della matrice |
| GPIO0 | CLK della matrice |
| RX (GPIO3) | CS della matrice |
| TX, RST | liberi |

Il VCC della matrice si prende **prima** del diodo.

### Perché è fatto così

- **Diodo:** la batteria carica arriva a 4,2 V, troppo per l'ESP. Il diodo toglie circa 0,8 V. La fascetta va verso l'ESP. Uno Schottky (es. 1N5818) non va bene: toglie solo 0,3 V.
- **Condensatore:** il WiFi assorbe corrente a picchi. Senza riserva la tensione cala e l'ESP si riavvia. La striscia va a GND. Si può usare un valore più grande (fino a 1000 µF circa).
- **Tre fili di segnale:** il MAX7219 richiede dati, clock e selezione; un solo pin non basta.
- **Matrice alla batteria:** il MAX7219 è specificato da 4 a 5,5 V. Sotto i 4 V di solito funziona, ma non è garantito.

### Prima di accendere

1. Verifica con il multimetro che non ci sia un cortocircuito tra il positivo e GND.
2. Controlla il verso di diodo e condensatore.
3. A circuito acceso misura sui pin dell'ESP: al massimo **3,6 V**, anche con la batteria carica.
4. Su GPIO0 e GPIO2 non mettere resistenze verso GND, altrimenti la scheda non si avvia.

## Ricarica

Il modulo TP4056 riceve 5 V dalla porta USB-C, carica la batteria fino a 4,2 V e la protegge da scarica eccessiva e cortocircuito.

- La batteria va su **B+ / B−**; interruttore e circuito su **OUT+ / OUT−**. Non collegare nulla del circuito direttamente alla batteria.
- Una spia indica la carica in corso, l'altra la carica finita (di solito rossa e blu o verde).
- **Tieni spento l'interruttore durante la ricarica:** con il circuito acceso il modulo può non capire quando la batteria è piena.
- Di norma il modulo carica a **1 A**: va bene per batterie da almeno 1000 mAh. Per batterie più piccole va ridotta la corrente cambiando la resistenza di programmazione.
- Alcuni moduli economici non si accendono con un cavo USB-C / USB-C: in quel caso usa un cavo USB-A / USB-C.

## Primo caricamento (con il cavo)

Serve [PlatformIO](https://platformio.org/). La libreria della matrice viene scaricata da sola.

1. Stacca il filo CS da RX.
2. Collega GPIO0 a GND e dai corrente.
3. Esegui `pio run -t upload`.
4. Togli GPIO0 da GND, ricollega CS, **stacca e ridai corrente**.

## Aggiornamenti via WiFi

1. Compila con `pio run`.
2. Collegati alla rete `MatrixMagica`.
3. Apri `http://192.168.4.1/update`.
4. Scegli `.pio/build/esp01_1m/firmware.bin` e premi "Aggiorna".
5. Aspetta il riavvio senza togliere corrente.

Le impostazioni salvate restano. Se compare `ERROR[11]: Invalid bootstrapping state`, stacca e ridai corrente (con GPIO0 non collegato a GND). Se un firmware caricato non si avvia, serve di nuovo il cavo.

### Modificare il codice senza perdere l'aggiornamento via WiFi

Nel codice le parti indispensabili sono segnate con `[OTA] NON TOCCARE`, quelle modificabili con dei limiti con `[OTA] ATTENZIONE`; le regole generali sono in cima a `src/main.cpp`. In breve: niente crash, niente blocchi e `firmware.bin` sotto i 375.000 byte.

## Uso

1. Collegati alla rete `MatrixMagica`, password `matrix8x8`.
2. La pagina si apre da sola; altrimenti vai su `http://192.168.4.1`.
3. Se l'immagine è storta, correggila con "Rotazione" e "Specchia".

`matrix8x8` è una password predefinita, visibile a chiunque legga il codice: è consigliabile cambiarla in `src/main.cpp`. Chi la conosce può anche aggiornare il firmware.

L'ultima scelta viene salvata 3 secondi dopo la modifica.

## Batteria

L'ESP misura la propria alimentazione (il pin ADC resta libero) e stima la tensione della batteria.

| Stato | Tensione stimata |
|---|---|
| in carica | da 4,15 V (rientra sotto 4,10 V) |
| buona | da 3,80 V |
| media | da 3,50 a 3,80 V |
| scarica | sotto 3,50 V (rientra sopra 3,60 V) |

Quando è scarica e la matrice è accesa, compare per 2 secondi al minuto l'icona di una batteria vuota.

La stima è approssimativa, e "in carica" è dedotto dalla sola tensione. Per la taratura confronta il sito con il multimetro e somma a `DIODE_DROP`, in `src/battery.h`, la differenza *multimetro − sito*. Il valore nel codice (0,77) comprende la caduta del diodo e l'errore di lettura del chip: è la taratura di un singolo esemplare e può variare da una scheda all'altra.

L'avviso non protegge la batteria dalla scarica completa: a questo pensa la protezione del modulo TP4056.

**Autonomia indicativa:** con circa 100 mA di consumo, 20–25 ore con una batteria da 3000 mAh.

## Struttura del progetto

| File | Contenuto |
|---|---|
| `src/main.cpp` | display, WiFi, server web |
| `src/web_page.h` | pagine del sito e dell'aggiornamento |
| `src/content.h` | immagini e animazioni |
| `src/storage.h` | salvataggio delle impostazioni |
| `src/battery.h` | lettura della batteria |
| `docs/` | schema del circuito |
| `platformio.ini` | configurazione di compilazione |

Per aggiungere un'immagine inserisci una voce in `IMAGES` in `src/content.h`: compare da sola sul sito.

## Licenza

Il codice e lo schema di questo progetto sono rilasciati con licenza [0BSD](LICENSE): chiunque può usarli, modificarli e distribuirli per qualsiasi scopo, anche commerciale, senza obbligo di citare l'autore. Sono forniti senza garanzie.

La licenza non copre le librerie usate, che mantengono la propria: [MD_MAX72XX](https://github.com/MajicDesigns/MD_MAX72XX) e il core Arduino per ESP8266 sono distribuiti con licenza LGPL 2.1. Chi distribuisce il firmware compilato deve rispettare anche le loro condizioni.
