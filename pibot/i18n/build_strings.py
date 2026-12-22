# Genera i18n/strings.json. Editar aquí: words = texto entero; "pantalla|texto" para un texto que cambia según la pantalla.
import json, os
W = {}
def add(d): W.update(d)
# --- encabezados, páginas y botones ---
add({'canción':'song','pivote':'pivot','batería':'drums','loop':'loop','melodía y loop':'melody and loop','Suena':'Plays','N.C.':'N.C.','secciones':'sections','acordes':'chords','melodía':'melody',
'delay':'delay','reverb':'reverb','mod.':'mod.','master':'master','amplitud':'amplitude','filtro':'filter','patrón':'pattern','detalle':'detail',
'interpret.':'perform.','interpretación':'performance','canciones':'songs','plantillas':'templates','generador':'generator','modulación':'modulation',
'MELODÍA':'MELODY','ACORDES':'CHORDS','BATERÍA':'DRUMS','TODOS':'ALL','−ACORDES':'−CHORDS','−BATERÍA':'−DRUMS','CANCIÓN':'SONG','INTERPRETACIÓN':'PERFORMANCE',
'sonido de los acordes':'chord sound','sonido de la melodía':'melody sound','sonido de la batería':'drum sound','nueva sección':'new section',
'sin uso':'unused','total':'total','plantilla':'template'})
# --- perillas (pie) ---
add({'Parte':'Part','Sección':'Section','Acorde':'Chord','Elige':'Pick','Gira':'Wheel','Nota':'Note','Idea':'Idea',
'Tono':'Key','dly|Tono':'Tone','rvb|Tono':'Tone','sndd|Tono':'Tune','sndd|tono':'tune','Vueltas':'Loops','Último':'Last','Modo':'Mode','Bloquear':'Lock',
'Borrar':'Delete','Duplicar':'Copy','Agregar':'Add','Rol':'Role','Base':'Base','Durac.':'Length','Tipo':'Type','Invers.':'Inv.','Grado':'Degree',
'Estilo':'Style','Lugar':'Place','Pivote':'Pivot','Pedal':'Pedal','V7':'V7','Relleno':'Fill','Variac.':'Var.','Energía':'Energy','Kit':'Kit',
'Caída':'Decay','caída':'decay','Volumen':'Volume','volumen':'volume','Sigue':'Follow','Altura':'Pitch','Posic.':'Pos.','Fuerza':'Velocity','Cuantiza':'Quantize','Grilla':'Grid',
'Tiempo':'Time','Repet.':'Repeats','Tamaño':'Size','Rapidez':'Rate','Prof.':'Depth','Realim.':'Feedbk.','Filtro':'Filter',
'Satur.':'Satur.','Compr.':'Comp.','Brillo':'Bright','Ataque':'Attack','Sostén':'Sustain','Final':'Release','glo|Final':'At end','Cant.':'Amount',
'Forma':'Shape','Dest.':'Dest.','Instrum.':'Target','Fase':'Phase','Repite':'Repeat','Rango':'Range','Largo':'Gate','Paso':'Rate','Acento':'Accent',
'Bajo':'Bass','Swing':'Swing','Humano':'Human','Direcc.':'Dir.','Densid.':'Density','Tempo':'Tempo','Transp':'Transp',
'Nombres':'Names','Métrica':'Meter','Metro':'Metro','Escala':'Scale','Ch ac.':'Ch chd','Ch mel':'Ch mel','Octava':'Octave','Arte':'Art','Idioma':'Language',
'Martil.':'Hammer','Cuerda':'String','Trémolo':'Tremolo','Cuerpo':'Body','Movim.':'Motion','Ancho':'Width','Aire':'Air','Grave':'Low','Medio':'Mid',
'Agudo':'High','Leslie':'Leslie','Ensamb.':'Ensemb.','Arco':'Bow','Golpe':'Attack','Metal':'Metal','Quinta':'Fifth','Batido':'Beat','F. corte':'F. cutoff',
'F. reson.':'F. reso.','Drive':'Drive','fino':'fine','mover':'move','Prog':'Prog','Melodía':'Melody','Acordes':'Chords','Batería':'Drums',
'Escala fija':'Scale lock','Canal acordes':'Chord channel','Canal melodía':'Melody channel','Octava melodía':'Melody octave','Octava de melodía':'Melody octave',
'Arte al tocar':'Art while playing','Metrónomo':'Metronome','Transponer':'Transpose','Al terminar':'At the end'})
# --- valores ---
add({'oyendo':'hearing','Oír':'Hear','Comp.':'Bars','Fuerza':'Velocity','Nueva':'New','Posic.':'Pos.','Durac.':'Dur.','Altura':'Pitch',
'suena en loop · la blanca cambia el acorde':'loops · a white key changes the chord','nota borrada':'note deleted','nota nueva':'new note',
'no hay lugar: acorta una nota':'no room: shorten a note','OCT+ agrega una nota después de la elegida':'OCT+ adds a note after the chosen one',
'sin notas · SELECT, K4 «Nueva» y OCT+':'no notes · SELECT, K4 «New» and OCT+','K2 fuerza · K3 borrar · K4 nueva · OCT+ hace':'K2 velocity · K3 delete · K4 new · OCT+ does it',
'SEL + K2: alteración · SELECT: más':'SEL + K2: accidental · SELECT: more',
': cuenta y graba 2 compases':': counts in, records 2 bars',
'escala fija: cada tecla, en la escala':'fixed scale: every key in the scale',
'canales':'channels','Canales':'Channels','ninguno':'none','sin afin.':'no pitch','OCT+ marca o quita · K3 prof. · K4 destino':'OCT+ marks or clears · K3 depth · K4 target',
'SELECT canales y fase · LFO P3: la matriz':'SELECT channels and phase · LFO P3: the matrix',' (no)':' (off)',
'ajustes':'settings','Fila':'Row','K1 la fila · K2 el valor · GLO: más':'K1 the row · K2 the value · GLO: more',
'Efecto':'Effect','Canal':'Channel','OCT+ prende o apaga · K3 cuánto':'OCT+ on or off · K3 how much','envíos: FX P6':'sends: FX P6',
'envíos: FX P6 · SEL+FX congela':'sends: FX P6 · SEL+FX freezes',' (y el loop)':' (and the loop)','congelada':'frozen',
'varias':'mixed','línea':'line','lin|Paso':'Step','lin|Largo':'Length','Alter.':'Accid.','silencio':'rest',
'sobre C · en cada acorde, desde su fundamental':'over C · on each chord, from its root','vacía · K2 o K3 ponen una nota':'empty · K2 or K3 add a note',

'el bajo va con su línea (SEQ Bajo, ARP P3)':'the bass follows its line (SEQ Bass, ARP P3)','secc. n.':'sect. n.',
'sí':'yes','no':'no','off':'off','abierto':'open','cerrado':'closed','bajos':'low','altos':'high','banda':'band','pasa bajos':'low-pass','pasa altos':'high-pass',
'pasa banda':'band-pass','mayor':'major','menor':'minor','dórico':'dorian','frigio':'phrygian','lidio':'lydian','mixol.':'mixol.','seno':'sine','triáng.':'tri.',
'sierra':'saw','cuadr.':'square','aleat.':'random','corte':'cutoff','afinación':'pitch','paneo':'pan','eco':'echo','espacio':'space','libre':'free',
'compás':'bar','acorde':'chord','nota':'note','nunca':'never','en vivo':'live','siempre':'always','pop':'pop','clásico':'classic','antes':'before',
'repartida':'spread','repart.':'spread','después':'after','altern.':'altern.','mediant.':'mediant.','neoclás.':'neoclass.','bloque':'block','rasgueo':'strum',
'arriba':'up','abajo':'down','ar-ab':'up-dn','arriba-abajo':'up-down','azar':'random','acústica':'acoustic','Acústica':'Acoustic','Lo-fi':'Lo-fi','Cuarto':'Room','Escobillas':'Brushes','Electro':'Electro','Tambores':'Toms','Estilo':'Style','cuarto':'room','escobillas':'brushes',
'tambores':'toms','electro':'electro','lo-fi':'lo-fi','808':'808','repite':'repeats','se detiene':'stops','detiene':'stops','sin cuenta':'none','fijo':'fixed',
'tono':'key','personal':'personal','directa':'direct','fuerte':'strong','suave':'soft','media':'medium','cada 2':'every 2','cada 3':'every 3','cada 4':'every 4',
'1º':'1st','alterna':'alternate','fund.':'root','1ª':'1st','2ª':'2nd','3ª':'3rd','otro':'other','en uso':'in use','estilo':'style','elegido aquí':'set here',
'digital':'digital','cinta':'tape','ping-pong':'ping-pong','sala':'room','salón':'hall','placa':'plate','shimmer':'shimmer','coro':'chorus','flanger':'flanger',
'ensamble':'ensemble','saturación':'saturation','compresión':'compression','congelar':'freeze','envíos':'sends','alternativo':'alternative','balada':'ballad',
'cine':'film','jazz':'jazz','neo soul':'neo soul','rap':'rap','trap':'trap','rock':'rock','shoegaze':'shoegaze','dream pop':'dream pop','post punk':'post punk',
'p.punk':'p.punk','mediantes':'mediants','neoclásico':'neoclassical','raro':'odd','dream':'dream','sin fin':'endless','English':'English','español':'español',
'muestras':'samples','síntesis':'synthesis','vacía':'empty','toma':'take','gajo':'slice','vuelta':'pass','más':'more','sonido':'sound','filtro extra':'extra filter',
'instrumento':'target','instrumento y fase':'target and phase','fase':'phase','modo':'mode','escala':'scale','rol':'role','grado':'degree','durac.':'length',
'tiempo':'time','tamaño':'size','rapidez':'rate','relleno':'fill','duplicar':'copy','borrar':'delete','kit':'kit','ritmo':'rhythm','octava':'octave',
'nombres':'names','transp':'transp','instrum.':'target','release':'release','realimentación':'feedback','pedal':'pedal','auto':'auto','aum':'aug','diat.':'diat.',
'domin.':'dom.','nueva':'new','en blanco':'blank','sostén':'sustain','tónica':'tonic','pánico':'panic','deshace':'undo','guarda':'save','silencio':'silence','congela':'freeze','octava ':'octave'})
# --- sonidos (familias y variantes del prototipo) ---
add({'Piano':'Piano','EP':'EP','Pad':'Pad','Órgano':'Organ','Cuerdas':'Strings','Pluck':'Pluck','Campana':'Bell','Drone':'Drone',
'Cola':'Grand','Vertical':'Upright','Íntimo':'Intimate','Síntesis':'Synth','Limpio':'Clean','Oscuro':'Dark','Lo-fi':'Lo-fi','Cálido':'Warm','Vidrio':'Glass',
'Nube':'Cloud','Jazz':'Jazz','Iglesia':'Church','Suave':'Soft','Rock':'Rock','Solo':'Solo','Lentas':'Slow','Pizz':'Pizz','Arpa':'Harp','Kalimba':'Kalimba',
'Seco':'Dry','Tubular':'Tubular','Celesta':'Celesta','Gamelán':'Gamelan','Órbita':'Orbit','Tierra':'Earth','Coral':'Choir','Viento':'Wind','Steinway B':'Steinway B','Metales':'Brass','Subida':'Scoop','Grano':'Grain','Fairlight':'Fairlight','Sintética':'Synth','Stab':'Stab','Metal FM':'FM Brass','ACERCA DE':'ABOUT','acerca de':'about','glo|Versión':'Version','glo|Base':'Based on','glo|Autor':'Author','glo|Código':'Code','glo|Gracias':'Thanks','Idioma':'Lang.','Idioma de pantalla':'Screen language','Copiar':'Copy','Fijar':'Lock','Pre-ret':'Pre-dly','Cuenta':'Count','Compás':'Meter','Nombre':'Names','Can. A':'Ch C','Can. M':'Ch M','Instr.':'Instr.','Envío':'Send','Corte':'Cutoff','Reson.':'Reson.','Vibrato':'Vibrato','Ondula':'Wobble','Jazzy':'Jazzy','Seca':'Dry','Brillante':'Bright','Corno':'Horn',
'muestras · vertical Knight':'samples · Knight upright'})
# --- secciones y canciones ---
add({'Verso':'Verse','Coro':'Chorus','Puente':'Bridge','Pre':'Pre','Intro':'Intro','Outro':'Outro','Trans.':'Trans.','Coda':'Coda','Demo pivote':'Pivot demo',
'Right Place':'Right Place','Daylight':'Daylight','Beauty':'Beauty','Eple':'Eple','Verso-Coro':'Verse-Chorus','Con precoro':'With pre-chorus','AABA':'AABA',
'Subida final':'Final lift','Pop':'Pop'})
# --- frases ---
add({'guardar la canción actual':'save the current song','guardada en el navegador':'saved in the browser','guardada en este navegador':'saved in this browser',
'OCT+ ejecuta · OCT− vuelve':'OCT+ runs · OCT− back','OCT+ guarda · OCT− vuelve':'OCT+ saves · OCT− back','OCT+ empieza en blanco · OCT− vuelve':'OCT+ starts blank · OCT− back','OCT+ la abre · OCT− vuelve':'OCT+ opens it · OCT− back','OCT+ agrega':'OCT+ adds','OCT+ borra la parte · OCT− no':'OCT+ deletes the part · OCT− no','OCT+ copia a todas':'OCT+ copies to all','reemplaza estructura · banco intacto':'replaces structure · bank kept','no crea progresiones':'creates no progressions',
'no reusa progresiones':'reuses no progressions','vista previa sobre una tríada':'preview on a triad','acorde que suena':'chord playing',
'todas juntas, como bloque':'all together, as a block','una cuerda tras otra, como guitarra':'one string after another, like a guitar','de abajo hacia arriba':'from bottom to top',
'de arriba hacia abajo':'from top to bottom','sube y baja':'up and down','notas al azar del acorde':'random chord notes','gira una perilla para ver qué hace':'turn a knob to see what it does',
'Acento: qué golpes suenan más fuerte':'Accent: which hits are louder','Acento: qué notas suenan más fuerte':'Accent: which notes are louder','Bajo: la nota grave, sostenida':'Bass: the low note, held',
'Swing: retrasa los golpes pares':'Swing: delays the even hits','Swing: retrasa las notas pares':'Swing: delays the even notes','Humano: pequeñas variaciones de tiempo y fuerza':'Human: small timing and velocity changes',
'Densidad: cuántas notas suenan':'Density: how many notes play','Dirección: abajo, arriba o alterna':'Direction: down, up or alternate','Velocidad: tiempo entre cuerdas':'Rate: time between strings',
'baja desde el nivel puesto':'dips from the set level','apagado (sube K3 Prof.)':'off (raise K3 Depth)','apagado':'off','apagado: filtro abierto':'off: filter open',
'K1 Cantidad lo enciende':'K1 Amount turns it on','una voz que se desafina y vuelve':'a voice that drifts and returns','dos voces, izquierda y derecha':'two voices, left and right',
'a toda la mezcla, al final':'on the whole mix, at the end','la realimentación da el silbido':'feedback makes the whistle','SELECT: envíos de cada instrumento':'SELECT: sends per instrument',
'SELECT: envíos · SEL + FX: congelar':'SELECT: sends · SEL + FX: freeze','SELECT: instrumento y fase':'SELECT: target and phase','envíos de cada instrumento':'sends per instrument',
'K1: ← pasa bajos · pasa altos →':'K1: ← low-pass · high-pass →','← pasa bajos':'← low-pass','pasa altos →':'high-pass →','SEL cambia':'SEL switches',
'nota sin soltar: tramo S':'held note: S segment','el decay natural del piano':'the piano\'s natural decay','sobre el decay natural del piano':'over the piano\'s natural decay',
'el Decay del pluck (EDIT)':'the pluck Decay (EDIT)','el Decay de la campana (EDIT)':'the bell Decay (EDIT)','release: el de amplitud':'release: from amplitude',
'el de amplitud':'from amplitude','la batería no tiene afinación':'drums have no pitch','reverb congelada · SEL + FX la suelta':'reverb frozen · SEL + FX releases it',
'congelada · SEL + FX la suelta':'frozen · SEL + FX releases it','reverb suelta':'reverb released','agregar al final':'add at the end','sección vacía':'empty section',
'sección vacía · REC para escribir':'empty section · REC to write','REC: escribir con el teclado':'REC: write with the keyboard','escribir con el teclado':'write with the keyboard',
'blanca: agrega':'white key: adds','blanca: lo reemplaza':'white key: replaces it','blanca: reemplaza y avanza':'white key: replaces, moves on','blanca: reemplaza, se queda':'white key: replaces, stays','REC FIJO':'REC HOLD','toca acordes para escribir':'play chords to write','OCT+ crea una variante para editar aparte':'OCT+ makes a variant to edit separately',
'crea una variante para editar aparte':'makes a variant to edit separately','OCT+ la borra':'OCT+ deletes it','OCT+ lo borra':'OCT+ deletes it','OCT+ la crea':'OCT+ creates it',
'K2 rol · OCT+ la crea':'K2 role · OCT+ creates it','K2 rol · OCT+ agrega':'K2 role · OCT+ adds','K2 rol · OCT+ la crea, sin usar':'K2 role · OCT+ creates it, unused',
'primero crea la sección: OCT+':'first create the section: OCT+','sin batería':'no drums','sin batería · K2 elige un estilo':'no drums · K2 picks a style',
'OCT+ lo copia a todas las partes':'OCT+ copies it to all parts','K1 o PRESETS: kit · ritmo: HOME P3':'K1 or PRESETS: kit · rhythm: HOME P3','el que sugiere el estilo':'the one the style suggests',
'elegido aquí · todas las partes':'set here · all parts','todas las partes':'all parts','sin batería en todas las partes':'no drums in any part',
'esta batería en todas las partes · SEL + REC deshace':'these drums in all parts · SEL + REC undoes','sin acordes: batería y melodía':'no chords: drums and melody',
'sin batería: acordes y melodía':'no drums: chords and melody','suena todo':'everything plays','pánico: todo en silencio':'panic: all silent',
'la canción termina: no modula · GLO P1 K3':'song ends: no modulation · GLO P1 K3','misma tonalidad: no modula · tono: P1 K3':'same key: no modulation · key: P1 K3',
'sin nota común: directa':'no common note: direct','sin pivote':'no pivot','pedal + bajo en la tónica':'pedal + bass on the tonic','al final':'at the end','al inicio':'at the start',
'K1: otra (atrás: las anteriores)':'K1: another (back: previous ones)','■ PLAY la toca en loop':'■ PLAY loops it','PRESETS · ALGORITHM · SELECT: filtro extra':'PRESETS · ALGORITHM · SELECT: extra filter',
'GLO ›':'GLO ›','vacía · REC y PLAY graban':'empty · REC and PLAY record','vacío · REC y PLAY para grabar':'empty · REC and PLAY to record','REC listo · PLAY y toca encima':'REC ready · PLAY and play along',
'graba la toma':'recording a take','toca: queda grabado en esta sección':'play: it\'s recorded in this section','ninguna nota cerca · gira K1':'no note nearby · turn K1',
'ninguna nota cerca':'no note nearby','¿borrar esta nota? OCT+':'delete this note? OCT+','¿borrar la toma de esta vuelta? OCT+':'delete this pass\'s take? OCT+',
'¿borrar esta parte?':'delete this part?','nada que cuantizar':'nothing to quantize','nota borrada':'note deleted','no hay nada que borrar':'nothing to delete',
'REC: toma de canción':'REC: song take','REC: por gajo (se repite)':'REC: by slice (repeats)','OCT− rueda':'OCT− wheel','la toma de esta vuelta':'this pass\'s take',
'nada que deshacer':'nothing to undo','no se pudo deshacer':'couldn\'t undo','no hay canción guardada':'no saved song','máximo 16 acordes':'16 chords max',
'máximo 24 partes':'24 parts max','máximo 24 partes: quedó sólo en SEQ':'24 parts max: kept only in SEQ','banco lleno (12)':'bank full (12)',
'el banco no tiene espacio para las progresiones nuevas':'the bank has no room for the new progressions','queda una sola parte':'only one part left','parte movida':'part moved',
'detén la canción para mover':'stop the song to move','no está en la canción':'not in the song','está en la canción':'in the song','página reservada':'reserved page',
'los parámetros llegarán aquí':'parameters will come here','idioma: español':'idioma: español','language: English':'language: English','teclado: acordes':'keyboard: chords','teclado: bajo':'keyboard: bass','REC BAJO':'REC BASS','líneas':'lines','toma cancelada':'take cancelled','nadie la usa':'nobody uses it','Línea':'Line','REC: termina la toma':'REC: ends the take','REC: graba aquí, sobre lo que suena':'REC: records here, over what plays','soltar sin usar: teclado → bajo':'release unused: keyboard → bass','octava bajo':'bass oct.',
'teclado: melodía':'keyboard: melody','mantener SEL cambia de modo':'hold SEL to switch mode','mantén HOME: cambia la vista':'hold HOME: switch view',
'desde cualquier pantalla':'from any screen','en lista editas la canción':'in the list you edit the song','SELECT recorre la canción':'SELECT walks the song',
'PLAY escucha · HOME: pivotes':'PLAY listens · HOME: pivots','blancas: grados':'white keys: degrees','negras: modificadores y pivotes':'black keys: modifiers and pivots',
'blancas y negras: notas de Fa a Sol':'white and black keys: notes from F to G','sostén: toca y suelta blancas':'sustain: play and release white keys','sube una octava':'up an octave',
'valor inválido':'invalid value','voz inválida':'invalid voice','Código copiado.':'Code copied.','Copia el texto del campo de nota.':'Copy the text from the note field.',
'Selecciona el texto y cópialo.':'Select the text and copy it.','Ese código no es una canción πbot válida.':'That code is not a valid πbot song.',
'Este navegador no tiene Web MIDI. Usa Chrome o Edge en el computador.':'This browser has no Web MIDI. Use Chrome or Edge on a computer.',
'elige un ritmo: aquí aparece su grilla (● acento · o normal · · fantasma)':'pick a rhythm: its grid shows here (● accent · o normal · · ghost)',
'πbot · ningún ritmo marcado':'πbot · no rhythm marked','firmware de acordes · FM-1':'chord firmware · FM-1','audición':'audition','(vacía)':'(empty)',
'tom agudo':'high tom','tom grave':'low tom','soltar sin usar: teclado → melodía':'release unused: keyboard → melody','soltar sin usar: teclado → acordes':'release unused: keyboard → chords',
'→ acordes':'→ chords','→ melodía':'→ melody','→ directo':'→ direct','↳ directo':'↳ direct','↳ misma tonalidad':'↳ same key','→ fin':'→ end','Modo del teclado':'Keyboard mode',
'Bloqueo de escala':'Scale lock','Bloqueo':'Lock','audio reiniciado:':'audio restarted:','filtro abierto':'filter open','filtro propio de acordes':'chord filter','filtro propio de melodía':'melody filter',
'detalle · bloque':'detail · block','nota (empieza con cada nota)':'note (restarts each note)','acorde (empieza con cada acorde)':'chord (restarts each chord)',
'compás (alineada a la canción)':'bar (aligned to the song)','las anteriores':'previous ones','los acordes':'the chords','la melodía':'the melody',
'sostén':'sustain','−8va':'−8va','REC':'REC','PLAY':'PLAY','SAVE':'SAVE','SEQ':'SEQ','FX':'FX','OCT':'OCT','SEL +':'SEL +','SEL + K1 lo mueve':'SEL + K1 moves it','sección':'section','todos':'all','fuerza {}':'velocity {}','justo':'on beat','gen|Largo':'Length','Entrada':'Count-in','glo|Entrada':'Count','Pre-ret.':'Pre-dly','cuantiza':'quantize','1 parte':'1 part'})
add({  # (Port 34, v4.65) lo que el recorrido en inglés encontró sin traducir
'Resonan.':'Reson.','Grosor':'Body','Ruido':'Noise','Ratio':'Ratio','Saturac.':'Saturat.','Barrido':'Sweep','Vocal':'Vowel',
'Va hacia':'Morph to','Posición':'Position','Glide':'Glide','mono':'mono','estéreo':'stereo','resorte':'spring','phaser':'phaser',
'bajo':'bass','BAJO':'BASS','sala':'room','salón':'hall','shimmer':'shimmer','coro':'chorus','flanger':'flanger','ensamble':'ensemble',
'ping-pong':'ping-pong','cinta':'tape','Leslie':'Leslie','Vibrato':'Vibrato','Lo-fi':'Lo-fi','Drive':'Drive','loop':'loop',
})
add({  # (Port 37) GLO P3 primeros pasos y el comienzo limpio
'primeros pasos':'first steps','Nueva':'New',
'Blanca: un acorde de la tonalidad':'White key: a chord of the key',
'Blanca + negra: 7, 9, sus4, inversión…':'White + black key: 7, 9, sus4, inversion…',
'SEQ, REC: escribe tus acordes':'SEQ, REC: write your chords',
'PLAY: escucha la canción':'PLAY: hear the song',
'HOME, en +: OCT+ agrega una sección':'HOME, on +: OCT+ adds a section','pasos':'steps',
'HOME K3: la tonalidad de la sección':'HOME K3: the section\'s key',
'SAVE P2 plantillas de estructura':'SAVE P2 structure templates',
'EDIT el sonido · FX los efectos':'EDIT the sound · FX the effects',
})
T = [
['{} semitonos','{} semitones'],['{} compases','{} bars'],['1 compás','1 bar'],['{} comp','{} bar'],['{} comp.','{} bar'],['{} tiempos','{} beats'],['1 tiempo','1 beat'],
['{} ms a {} BPM','{} ms at {} BPM'],['cola {}','tail {}'],['{}× en la canción','{}× in the song'],['está {} veces en la canción','{} times in the song'],
['está 1 vez en la canción','once in the song'],['{} partes callan','{} parts are silent'],['1 parte calla','1 part is silent'],['{} acordes','{} chords'],['{} notas','{} notes'],
['gajo {} notas','slice {} notes'],['toma {} notas','take {} notes'],['gajo {} notas · OCT+ abre','slice {} notes · OCT+ opens'],['toma {} notas · OCT+ abre','take {} notes · OCT+ opens'],
['pivote {}','pivot {}'],['¿borrar {}?','delete {}?'],['¿borrar {}? OCT+','delete {}? OCT+'],['¿duplicar {}?','duplicate {}?'],['¿borrar el gajo {}? OCT+','delete the {} slice? OCT+'],
['OCT+ a la canción, tras parte {}','OCT+ to the song, after part {}'],['OCT+ cuantiza a {} al {}%','OCT+ quantizes to {} at {}%'],['OCT+ cuantiza esta vuelta a {} al {}%','OCT+ quantizes this pass to {} at {}%'],
['cuantizado a {} al {}%','quantized to {} at {}%'],['gajo borrado: {}','slice deleted: {}'],['toma borrada: vuelta {}','take deleted: pass {}'],['base {} por acorde','base {} per chord'],
['{} en el bajo, a ambos lados','{} in the bass, both sides'],['{} → parte {} en {}','{} → part {} in {}'],['{} no existe en {}','{} doesn\'t exist in {}'],['{} no existe','{} doesn\'t exist'],
['desde la parte {}','from part {}'],['audición: {}','audition: {}'],['Canción cargada: {}','Song loaded: {}'],['sesión recuperada: {}','session restored: {}'],
['deshecho ({} más)','undone ({} more)'],['deshecho','undone'],['+ parte: {}','+ part: {}'],['+ sección: {}','+ section: {}'],['+ {}','+ {}'],['octava de melodía {}','melody octave {}'],['octava del bajo {}','bass octave {}'],['línea {}: cuenta y graba 1 compás','line {}: counts in, records 1 bar'],['línea {}: desde el próximo compás','line {}: from the next bar'],['línea {}: nada grabado','line {}: nothing recorded'],['línea {} grabada · sin usar','line {} recorded · unused'],['línea {} grabada','line {} recorded'],['OCT+ borra la línea {}','OCT+ deletes line {}'],['la usan: {}','used by: {}'],['línea {} borrada','line {} deleted'],
['{} (calla)','{} (silent)'],['último ×{}','last ×{}'],['→ pivote {}','→ pivot {}'],['↳ pivote {}','↳ pivot {}'],['{} a {} → {}','{} at {} → {}'],['crea vacías: {}','creates empty: {}'],
['reusa: {}','reuses: {}'],['sonido de {}','{} sound'],['filtro propio de {}','{} filter'],['suena: {}','playing: {}'],['plantilla {}','template {}'],['estructura · {}','structure · {}'],
['{}: calla · K2 otro','{}: silent · K2 another'],['{}: sin función','{}: no function'],['{}: sin uso todavía','{}: unused yet'],['{} · pendiente','{} · pending'],['{} · sigue sonando','{} · keeps playing'],
['{} (dos pulsos)','{} (two beats)'],['fase: {}','phase: {}'],['instrumento: {}','target: {}'],['sobre {}','over {}'],['{} Hz en Do central','{} Hz at middle C'],['teclado · {}','keyboard · {}'],
['el gajo {}','the {} slice'],['{} · última parte','{} · last part'],['vuelta {}','pass {}'],['idea {}','idea {}'],['canción {}','song {}'],['fuerza {}','vel {}'],['gajo · {}','slice {}'],['toma · {}','take {}'],['{} partes','{} parts'],['en {}','in {}'],['{} justo','{} on beat'],
]
W.update({'ALGORITHM variante':'ALGORITHM variant','SEL+ALGORITHM fábrica':'SEL+ALGORITHM factory','SELECT drive':'SELECT drive','SELECT macros':'SELECT macros',
'SELECT filtro':'SELECT filter','drive':'drive','FM 2 op.':'FM 2 op.','FM 6 op. · alg. 5':'FM 6 op. · alg. 5','síntesis':'synthesis','muestras · Knight':'samples · Knight','instr.':'instr.','nombre':'names',
'GLO otra vez: siguiente página':'GLO again: next page','tempo y tono':'tempo & key','avanza':'moves on','pulsos por minuto de toda la canción':'beats per minute, whole song','sube o baja toda la canción':'moves the whole song up or down',
'repite: vuelve al inicio · detiene: para':'repeats: back to start · stops: ends','compases de cuenta antes de sonar':'count-in bars before playing','cómo se escriben los acordes':'how chords are spelled',
'pulsos por compás de la canción':'beats per bar','clic en cada pulso':'click on every beat','la melodía no sale de la escala':'melody stays in the scale','canal MIDI de los acordes':'MIDI channel for chords',
'canal MIDI de la melodía':'MIDI channel for melody','corre el teclado de la melodía':'shifts the melody keyboard','dibujo en pantalla mientras suena':'drawing on screen while playing','idioma de la pantalla':'screen language',
'saturación antes del filtro':'saturation before the filter','SEL acordes ↔ melodía':'SEL chords ↔ melody','EDIT P3 loop':'EDIT P3 loop','PRESETS kit':'PRESETS kit','ritmo en HOME P3':'rhythm in HOME P3',
'SELECT envíos':'SELECT sends','SEL+FX congela':'SEL+FX freezes','SELECT instrumento y fase':'SELECT instrument and phase','semitono':'semitone','sonido':'sound','filtro':'filter','LOOP':'LOOP','BATERÍA':'DRUMS','ACORDES':'CHORDS','MELODÍA':'MELODY','TODOS':'ALL',
'K1 ← pasa bajos':'K1 ← low-pass','pasa altos →':'high-pass →','envíos':'sends','macros':'macros','saturación · SELECT macros':'saturation · SELECT macros','K2 estilo · OCT+ copia a todas':'K2 style · OCT+ copies to all','sin batería':'no drums','filtro fijo · SELECT drive':'fixed filter · SELECT drive'})
add({  # (Port 41) EDIT P5, la mezcla
'mezcla':'mix','Loop':'Loop','la base':'backing','SELECT melodía · con SEL, fino':'SELECT melody · with SEL, fine',
'SELECT la base · con SEL, fino':'SELECT backing · with SEL, fine'})
add({  # (0.48-0.50) el acorde en el encabezado; el compás de cada sección; las 12 maneras del ARP
'charleston':'charleston','tresillo':'tresillo','hemiola':'hemiola','contratiempo':'offbeat','2 y 4':'2 and 4','2 y 3':'2 and 3','2º pulso':'2nd pulse','bossa':'bossa','clave':'clave','campana':'bell','galope':'gallop','sincopado':'syncopated','Toque':'Style','Manera':'Way','una vez':'once','sin usar':'unused','secc. {}':'sect. {}','K1: la manera que editas':'K1: the way you edit'})
T += [['OCT+ borra la nota {}','OCT+ deletes note {}'],['nota {}: {} · {} · {} · fuerza {}','note {}: {} · {} · {} · velocity {}'],['manera {}','way {}'],['bajo {}','bass {}'],['{} canales','{} channels'],['línea {}','line {}'],['paso {}','step {}'],['desde el {}','from {}'],['secc. {}','sect. {}'],['{} · base {} por acorde','{} · base {} per chord']]
add({  # (0.52) REC TIEMPO
'REC TIEMPO':'REC TIME','blanca: acorde nuevo en su corchea':'white key: new chord on its eighth','PLAY: cuenta y graba a tiempo':'PLAY: counts in, records in time',
'REC o PLAY: termina':'REC or PLAY: ends','cada acorde dura hasta el siguiente':'each chord lasts until the next'})
add({  # (0.53) GLO teclas: la ayuda memoria del teclado
'teclas':'keys','sus4':'sus4','sus2':'sus2','inv1':'inv1','inv2':'inv2','prestado':'borrowed'})
add({  # (0.54) pulido: avisos, la pantalla pivote en palabras
'REC apagado':'REC off','PLAY: vacía la sección, cuenta y graba':'PLAY: clears the section, counts in, records',
'cambia de tonalidad sin acorde puente':'changes key with no bridge chord','la nota común sostiene el cambio':'the common note carries the change',
'½ tiempo':'½ beat'})
T += [['{}: {} en {} y {} en {}','{}: {} in {} and {} in {}'],['{}: el V7 de {}','{}: the V7 of {}'],['{}: el ii-V de {}','{}: the ii-V of {}']]
T += [['cuenta: {}','count-in: {}'],['grabando · compás {}','recording · bar {}']]
T += [['filtro fijo de {}','fixed filter for {}'],['de fábrica: {}','factory: {}'],['OCT+ a la canción, tras parte {}','OCT+ to the song, after part {}']]
add({  # (0.62) EDIT, el mezclador; FX P5, el filtro
'LOOP':'LOOP','SELECT canal':'SELECT channel','PRESETS sonido':'PRESETS sound','PRESETS kit':'PRESETS kit','SEL+ALGORITHM fábrica':'SEL+ALGORITHM factory',
'el loop, en LOOP':'the loop, in LOOP','el sonido de la melodía':"the melody's sound",'suena con los acordes':'plays with the chords',
'la del estilo':"the style's",'después del sonido':'after the sound','SELECT drive':'SELECT drive','SELECT filtro':'SELECT filter','saturación':'saturation',
'Cantidad':'Amount'})
add({  # (0.63) ENV: el instrumento
'el bajo suena con los acordes':'the bass plays with the chords','PRESETS un bajo propio':'PRESETS a bass of its own'})
add({  # (0.64) REC mantenido: qué grabar
'¿qué grabas?':'record what?','agrega':'adds','fijo':'fixed','a tiempo':'in time','melodía (en el loop)':'melody (in the loop)',
'blanca: graba ahí':'white key: records there','suelta REC: nada':'release REC: nothing'})
T += [['línea de bajo {}','bass line {}']]
add({  # (0.73) SAVE: ocho lugares, la acción de K2, el nombre al azar
'Acción':'Action','Abrir':'Open','Guardar':'Save','lugar libre':'empty','lugar libre: nada que abrir':'empty: nothing to open',
'lugar libre: nada que borrar':'empty: nothing to delete','OCT+ guarda aquí lo que suena':'OCT+ saves what plays here',
'OCT+ guarda los cambios':'OCT+ saves the changes','OCT+ otra vez la reemplaza':'OCT+ again to replace it',
'OCT+ la reemplaza por lo que suena':'OCT+ replaces it with what plays','OCT+ otra vez la borra':'OCT+ again to delete it',
'OCT+ la borra':'OCT+ deletes it','borrada':'deleted','no se pudo borrar':"couldn't delete",'no se pudo abrir':"couldn't open",
'no hay lugar libre: SAVE':'no empty place: SAVE'})
T += [['guardada en {}: {}','saved in {}: {}']]
add({  # (0.74) GLO teclas: qué dan las blancas con una negra apretada
'prestado: los grados del modo menor':'borrowed: the degrees of the minor mode','prestado: los grados del modo mayor':'borrowed: the degrees of the major mode',
'mantén una negra: ves qué dan las blancas':'hold a black key: see what the whites play'})
add({  # (0.75) «abierto» en SEQ; SEQ mantenido: las teclas; HOME: SEL + K1 mueve la parte
'Abierto':'Open','SEL + K1 la mueve':'SEL + K1 moves it','SEQ mantenido: las teclas':'hold SEQ: the keys'})
add({  # (0.76) ARP P3: copiar una línea de bajo a la primera libre
'no hay línea libre':'no free line','después, edítala en P4':'then edit it on P4'})
T += [['OCT+ la copia en la línea {}','OCT+ copies it to line {}'],['línea {} copiada en la {}','line {} copied to {}']]
json.dump({'_doc':'Textos de pantalla de πbot (prototipo y firmware). El código escribe en español; se traduce al dibujar. words: texto entero (o "pantalla|texto" cuando cambia según la pantalla). templates: [español, inglés], {} = parte variable, que a su vez se traduce.',
           'words':W,'templates':T}, open(os.path.join(os.path.dirname(__file__),'strings.json'),'w'), ensure_ascii=False, indent=1)
print(len(W), len(T))
