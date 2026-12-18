/* πbot · batería curada
 *
 * Cada estilo tiene, por métrica, cuatro ritmos escritos a mano (A, B, C, D) y un relleno. Nada se sortea:
 * lo que se escucha es lo que está escrito aquí. Sólo la fuerza lleva una pequeña humanización fija.
 *
 * Cada voz es una cadena de un compás (16 semicorcheas en 4/4, 12 en 3/4 y 6/8) o de dos (frase de dos
 * compases). El relleno ocupa la segunda mitad del último compás (8 o 6 semicorcheas).
 *
 * Una casilla dice si suena, con qué fuerza y en qué energías (suave · media · fuerte):
 *   .  nada
 *   X x g   acento · normal · fantasma — en las tres energías
 *   M m h   acento · normal · fantasma — media y fuerte
 *   F f q   acento · normal · fantasma — sólo fuerte
 *   A a     acento · normal — suave y media (en fuerte lo reemplaza otra voz)
 *   N n     acento · normal — sólo media
 *   S s     acento · normal — sólo suave (p. ej. aro en vez de caja)
 * Así las tres energías también están escritas a mano, en la misma línea.
 * Sin malloc ni libc: apto para el firmware. */
#include "pivot_core.h"

enum { POP = 1, ROCK, ALT, SHOE, DREAM, BALADA, CINE, JAZZ, NEOSOUL, RAP, TRAP, ELECTRO, POSTPUNK, BREAK };
#define K  PV_DV_KICK
#define S  PV_DV_SNARE
#define H  PV_DV_HAT
#define O  PV_DV_OPEN
#define R  PV_DV_RIDE
#define C  PV_DV_CLAP
#define TL PV_DV_TOMLO
#define TH PV_DV_TOMHI
#define X  PV_DV_CRASH
#define FILL 4

typedef struct { const char *name; uint8_t kit, swing, crash; } dstyle;
static const dstyle DS[] = {
    {"pop", PV_KIT_ACOUSTIC, 50, 1}, {"rock", PV_KIT_ACOUSTIC, 50, 1}, {"alternativo", PV_KIT_ACOUSTIC, 50, 1},
    {"shoegaze", PV_KIT_ROOM, 50, 1}, {"dream pop", PV_KIT_LOFI, 50, 1}, {"balada", PV_KIT_BRUSH, 50, 0},
    {"cine", PV_KIT_TOMS, 50, 1}, {"jazz", PV_KIT_BRUSH, 64, 0}, {"neo soul", PV_KIT_LOFI, 58, 0},
    {"rap", PV_KIT_LOFI, 56, 0}, {"trap", PV_KIT_808, 50, 1}, {"electro", PV_KIT_ELECTRO, 50, 1},
    {"post punk", PV_KIT_ROOM, 50, 1},          /* al final: los números de los estilos anteriores no cambian */
    {"breakbeat", PV_KIT_LOFI, 50, 1},          /* (0.74) el break sampleado, recto, bajo pads (Schnauss temprano) */
};
#define NDS ((int)(sizeof DS / sizeof DS[0]))

typedef struct { uint8_t style, meter, var; const char *v[PV_NDV]; } dpat;

static const dpat DP[] = {
/* ================= 4/4 ================= */
/* pop: A básico (suave con aro) · B cuatro en el piso, hi-hat abierto en fuerte · C semicorcheas · D medio tiempo */
{POP, PV_M44, 0, {[K]="X.......X.m...f.", [S]="....M.......M...", [C]="....s.......s...", [H]="x.x.x.x.x.x.x.a.", [O]="..............f."}},
{POP, PV_M44, 1, {[K]="X...m...X...m...", [S]="....X.......X...", [C]="....m.......m...", [H]="g.a.g.a.g.a.g.a.", [O]="..f...f...f...f."}},
{POP, PV_M44, 2, {[K]="X..m..X...X..m..", [S]="....X..q....X.qh", [H]="xhxhxhxhxhxhxhxh"}},
{POP, PV_M44, 3, {[K]="X.....m...X.....", [S]="........X.......", [H]="x.x.x.x.x.x.x.x."}},
{POP, PV_M44, FILL, {[K]="X...m...", [S]="xfxfa.a.", [TH]="....mf..", [TL]="......mf"}},
/* rock: A ride en fuerte · B abierto al final · C bombo sincopado · D medio tiempo con ride */
{ROCK, PV_M44, 0, {[K]="X.......X.X.....", [S]="....X.......X...", [H]="A.a.A.a.A.a.A.a.", [R]="F.f.F.f.F.f.F.f."}},
{ROCK, PV_M44, 1, {[K]="X.....X.X.......", [S]="....X.......X...", [H]="x.x.x.x.x.x.x.s.", [O]="..............m."}},
{ROCK, PV_M44, 2, {[K]="X..x..x.X..x....", [S]="....X.......X.f.", [H]="x.x.x.x.x.x.x.x."}},
{ROCK, PV_M44, 3, {[K]="X.....X...X.....", [S]="........X.......", [R]="m.m.m.m.m.m.m.m.", [H]="s.s.s.s.s.s.s.s."}},
{ROCK, PV_M44, FILL, {[K]="X...x...", [S]="xfxf....", [TH]="....xf..", [TL]="......xf"}},
/* alternativo: A motorik · B sincopado · C toms sin caja (suave) · D medio tiempo con ride */
{ALT, PV_M44, 0, {[K]="X.......X.X.....", [S]="....X.......X...", [H]="xfxfxfxfxfxfxfxf"}},
{ALT, PV_M44, 1, {[K]="X..m..X...m.....", [S]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{ALT, PV_M44, 2, {[K]="X.....X...X.....", [TL]="X..x..x...x..x..", [S]="....m.......m...", [H]="x.x.x.x.x.x.x.x."}},
{ALT, PV_M44, 3, {[K]="X.........X.....", [S]="........X.......", [R]="x.x.x.x.x.x.x.x."}},
{ALT, PV_M44, FILL, {[TH]="xfx.....", [TL]="...xfx..", [S]="......xF"}},
/* shoegaze: A ride lavado · B abiertos (cerrados en suave) · C tom de piso · D medio tiempo de dos compases */
{SHOE, PV_M44, 0, {[K]="X.........X.....", [S]="........X.......", [R]="xqxqxqxqxqxqxqxq"}},
{SHOE, PV_M44, 1, {[K]="X.......X.m.....", [S]="....X.......X...", [O]="m.m.m.m.m.m.m.m.", [H]="s.s.s.s.s.s.s.s."}},
{SHOE, PV_M44, 2, {[K]="X.........X.....", [S]="....X.......X...", [TL]="x.x.x.x.x.x.x.x.", [X]="f..............."}},
{SHOE, PV_M44, 3, {[K]="X.........m.....X...............", [S]="........X.......", [R]="x.x.x.x.x.x.x.x."}},
{SHOE, PV_M44, FILL, {[TH]="xfx.....", [TL]="...xfxf.", [S]=".......X"}},
/* dream pop: A básico · B caja de ritmos con aro · C shaker en semicorcheas · D medio tiempo */
{DREAM, PV_M44, 0, {[K]="X.......m.X.....", [S]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{DREAM, PV_M44, 1, {[K]="X..m....X.......", [C]="....X.......X...", [S]="....f.......f...", [H]="x.x.x.x.x.x.x.x."}},
{DREAM, PV_M44, 2, {[K]="X.......X.......", [S]="....X.......X...", [H]="xgxgxgxgxgxgxgxg"}},
{DREAM, PV_M44, 3, {[K]="X.........m.....X...............", [S]="........X.......", [H]="x...x...x...x...", [R]="f.f.f.f.f.f.f.f."}},
{DREAM, PV_M44, FILL, {[K]="X.......", [S]="..x.x.xf"}},
/* balada (escobillas): A básico, suave con aro · B ride · C semicorcheas · D medio tiempo */
{BALADA, PV_M44, 0, {[K]="X.......X.......", [S]="....M.......M...", [C]="....s.......s...", [H]="x.x.x.x.x.x.x.x."}},
{BALADA, PV_M44, 1, {[K]="X.........m.....", [S]="....X.......X...", [R]="x.x.x.x.x.x.x.x."}},
{BALADA, PV_M44, 2, {[K]="X.......X.m.....", [S]="....X.......X..g", [H]="xgxgxgxgxgxgxgxg"}},
{BALADA, PV_M44, 3, {[K]="X.........m.....", [S]="........M.......", [C]="........s.......", [H]="x.x.x.x.x.x.x.x."}},
{BALADA, PV_M44, FILL, {[K]="X.......", [S]="x.x.xfxf"}},
/* cine (toms): A 3+3+2 · B golpe grande · C toms en semicorcheas · D pulso lento de dos compases */
{CINE, PV_M44, 0, {[K]="X.....m.........", [TL]="X.....X.....X...", [TH]="...h.....h....h."}},
{CINE, PV_M44, 1, {[K]="X.......m.......", [TL]="x.......x.......", [TH]="....h.......h...", [X]="f..............."}},
{CINE, PV_M44, 2, {[K]="X.......X.......", [TL]="xhxhxhxhxhxhxhxh", [TH]="....M.......M..."}},
{CINE, PV_M44, 3, {[K]="X...............", [TL]="X...............X.......X.......", [TH]="........h......."}},
{CINE, PV_M44, FILL, {[TH]="xfxf....", [TL]="....xfxF"}},
/* jazz (swing): A ride + hi-hat en 2 y 4 · B escobillas · C comping de dos compases · D ride en negras */
{JAZZ, PV_M44, 0, {[R]="x...X.x.x...X.x.", [H]="....x.......x...", [K]="h...h...h...h...", [S]="..........h...f."}},
{JAZZ, PV_M44, 1, {[S]="g...g.g.g...g.g.", [H]="....x.......x...", [K]="h.......h......."}},
{JAZZ, PV_M44, 2, {[R]="x...X.x.x...X.x.", [H]="....x.......x...", [S]="......m........." "..h.......m...h.", [K]="h...h...h...h...h...h...h.....m."}},
{JAZZ, PV_M44, 3, {[R]="x...x...x...x...", [H]="....x.......x...", [S]="g.g.g.g.g.g.g.g."}},
{JAZZ, PV_M44, FILL, {[K]="......m.", [S]="..x.xfxX"}},
/* neo soul (atrasado): A caja fantasma · B bombo suelto · C aro · D medio tiempo */
{NEOSOUL, PV_M44, 0, {[K]="X......mX.m.....", [S]="....X.g.....X.h.", [H]="xgxgxgxgxgxgxgxg"}},
{NEOSOUL, PV_M44, 1, {[K]="X.....m...X..m..", [S]="....X.......X...", [C]="....f.......f...", [H]="x.x.x.x.x.x.x.x."}},
{NEOSOUL, PV_M44, 2, {[K]="X......mX.......", [C]="....X.......X...", [S]="....f.......f...", [H]="xgx.xgx.xgx.xgx."}},
{NEOSOUL, PV_M44, 3, {[K]="X.........m..m..", [S]="........X.....h.", [H]="xgxgxgxgxgxgxgxg", [O]="......f........."}},
{NEOSOUL, PV_M44, FILL, {[K]="X.....m.", [S]="..h.x.hX"}},
/* rap: A boom bap · B frase de dos compases · C abierto · D aro */
{RAP, PV_M44, 0, {[K]="X......m..X.....", [S]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{RAP, PV_M44, 1, {[K]="X.....m...X.......X.m.....X..m..", [S]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{RAP, PV_M44, 2, {[K]="X..m......X.....", [S]="....X..h....X...", [H]="xgxgxgxgxgxgxgsg", [O]="..............m."}},
{RAP, PV_M44, 3, {[K]="X......m.mX.....", [C]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{RAP, PV_M44, FILL, {[S]="....X...", [H]="x.x....."}},
/* trap: A clap en medio tiempo · B redoble de hi-hat · C abiertos · D frase de dos compases */
{TRAP, PV_M44, 0, {[K]="X......m..X.....", [C]="........X.......", [H]="XmxmXmxmXmxmXmxm"}},
{TRAP, PV_M44, 1, {[K]="X.........X...m.", [C]="........X.......", [H]="XmxmXmxmXmxmXmxmXmxmXmxmXmxmfFfF"}},
{TRAP, PV_M44, 2, {[K]="X..m..X...X.....", [C]="........X.......", [H]="X.x.X.a.X.x.X.a.", [O]="......f.......f."}},
{TRAP, PV_M44, 3, {[K]="X.........X.....X.....m.........", [C]="........X.......", [H]="XmxmXmxmXmxmXmxm"}},
{TRAP, PV_M44, FILL, {[K]="X..x...x", [S]=".....xxx", [H]="xxxxxxxx", [C]="....X..."}},
/* electro: A 4x4 con abiertos en fuerte · B caja · C quebrado · D medio tiempo */
{ELECTRO, PV_M44, 0, {[K]="X...X...X...X...", [C]="....X.......X...", [H]="..a...a...a...a.", [O]="..f...f...f...f."}},
{ELECTRO, PV_M44, 1, {[K]="X...X...X...X...", [S]="....X.......X...", [H]="xgxgxgxgxgxgxgxg"}},
{ELECTRO, PV_M44, 2, {[K]="X.....X...X.....", [C]="....X.......X...", [H]="x.x.x.x.x.x.x.x."}},
{ELECTRO, PV_M44, 3, {[K]="X.........X.....", [C]="........X.......", [H]="x.x.x.x.x.x.x.s.", [O]="..............m."}},
{ELECTRO, PV_M44, FILL, {[K]="X...X...", [S]="x.xfxfxf"}},
/* post punk (cuarto seco, recto): A hi-hat en semicorcheas que empuja, bombo en 1 y 3 · B bombo en negras con abierto
   al final (disco punk) · C tribal de toms, la caja entra en media y fuerte · D medio tiempo frío: caja en el 3, corcheas */
{POSTPUNK, PV_M44, 0, {[K]="X.......X.f.....", [S]="....X.......X...", [H]="xgxgxgxgxgxgxgxg"}},
{POSTPUNK, PV_M44, 1, {[K]="X...X...X...X...", [S]="....X.......X...", [H]="xgxgxgxgxgxgxgag", [O]="..............f."}},
{POSTPUNK, PV_M44, 2, {[K]="X.......X.......", [TL]="X.x.x.x.X.x.x.x.", [TH]="......x.......x.", [S]="....m.......m..."}},
{POSTPUNK, PV_M44, 3, {[K]="X.........X.....", [S]="........X.......", [H]="a.a.a.a.a.a.a.a.", [R]="f.f.f.f.f.f.f.f."}},
{POSTPUNK, PV_M44, FILL, {[K]="X.......", [S]="xfxf....", [TL]="....x.xX"}},
/* (0.74) breakbeat (IDM, Ulrich Schnauss temprano; sólo 4/4): A break clásico de dos compases, caja fantasma en media y
   fuerte, semicorcheas de hi-hat en fuerte · B break con semicorcheas (en suave, corcheas) y abierto en fuerte · C medio
   tiempo para pads, ride en fuerte · D picado de dos compases: bombo corrido, redoble de caja al final en fuerte */
{BREAK, PV_M44, 0, {[K]="X.X.......Xm....X.X.......X.....", [S]="....X..h.h..X..h....X..h.h....x.", [H]="x.xqx.xqx.xqx.xq"}},
{BREAK, PV_M44, 1, {[K]="X......mX.X.....", [S]="....X..g.g..X...", [H]="xhxhxhxhxhxhxhxh", [O]="..........f....."}},
{BREAK, PV_M44, 2, {[K]="X.........m.X...", [S]="........X.....h.", [H]="xgxgxgxgxgxgxgxg", [R]="F...F...F...F..."}},
{BREAK, PV_M44, 3, {[K]="X..X..X...X.....X..X......X.X...", [S]="....X..g.X..X.......X..g..g.XfXf", [H]="x.xmx.x.x.xmx.x."}},
{BREAK, PV_M44, FILL, {[K]="X.....m.", [S]="..xgxfxX"}},

/* ================= 3/4 ================= */
{POP, PV_M34, 0, {[K]="X.......m...", [S]="....M...m...", [C]="....s...s...", [H]="x.x.x.x.x.x."}},
{POP, PV_M34, 1, {[K]="X...m.......", [S]="........X...", [H]="x.x.x.x.x.x."}},
{POP, PV_M34, 2, {[K]="X.....m.....", [S]="....X.h.X...", [H]="xhxhxhxhxhxh"}},
{POP, PV_M34, 3, {[K]="X.................m.....", [S]="............X...........", [H]="x...x...x..."}},
{POP, PV_M34, FILL, {[TH]="xf....", [S]="..xf..", [TL]="....xf"}},
{ROCK, PV_M34, 0, {[K]="X.........f.", [S]="....X...X...", [H]="x.x.x.x.x.x."}},
{ROCK, PV_M34, 1, {[K]="X.....m.X...", [S]="....X.......", [H]="A.a.a.a.a.a.", [R]="F.f.f.f.f.f."}},
{ROCK, PV_M34, 2, {[K]="X..x..X.....", [S]="....X...X...", [H]="x.x.x.x.x.x."}},
{ROCK, PV_M34, 3, {[K]="X...........X.....m.....", [S]="............X...........", [R]="m.m.m.m.m.m.", [H]="s.s.s.s.s.s."}},
{ROCK, PV_M34, FILL, {[S]="xfxf..", [TL]="....xX"}},
{ALT, PV_M34, 0, {[K]="X.......X...", [S]="....X.......", [H]="x.x.x.x.x.x."}},
{ALT, PV_M34, 1, {[K]="X..m..X.....", [S]="........X...", [H]="xfxfxfxfxfxf"}},
{ALT, PV_M34, 2, {[K]="X.....X.....", [TL]="X..x..x...x.", [S]="........m...", [H]="x.x.x.x.x.x."}},
{ALT, PV_M34, 3, {[K]="X...........X.....m.....", [S]="............X...........", [R]="x.x.x.x.x.x."}},
{ALT, PV_M34, FILL, {[TH]="xfx...", [TL]="...xfx"}},
{SHOE, PV_M34, 0, {[K]="X...........", [S]="........X...", [R]="xqxqxqxqxqxq"}},
{SHOE, PV_M34, 1, {[K]="X.......m...", [S]="....X.......", [O]="m.m.m.m.m.m.", [H]="s.s.s.s.s.s."}},
{SHOE, PV_M34, 2, {[K]="X...........", [S]="....X...X...", [TL]="x.x.x.x.x.x.", [X]="f..........."}},
{SHOE, PV_M34, 3, {[K]="X.................m.....", [S]="............X...........", [R]="x.x.x.x.x.x."}},
{SHOE, PV_M34, FILL, {[TH]="xfx...", [TL]="...xfX"}},
{DREAM, PV_M34, 0, {[K]="X.......m...", [S]="....X.......", [H]="x.x.x.x.x.x."}},
{DREAM, PV_M34, 1, {[K]="X...........", [C]="....X...X...", [S]="....f...f...", [H]="x.x.x.x.x.x."}},
{DREAM, PV_M34, 2, {[K]="X.....m.....", [S]="........X...", [H]="xgxgxgxgxgxg"}},
{DREAM, PV_M34, 3, {[K]="X.................m.....", [S]="............X...........", [H]="x...x...x..."}},
{DREAM, PV_M34, FILL, {[K]="X.....", [S]="..x.xf"}},
{BALADA, PV_M34, 0, {[K]="X...........", [S]="....x...x...", [H]="x...x...x..."}},
{BALADA, PV_M34, 1, {[K]="X.......m...", [S]="....X.......", [H]="x.x.x.x.x.x."}},
{BALADA, PV_M34, 2, {[K]="X...........", [S]="....X...g...", [H]="xgxgxgxgxgxg"}},
{BALADA, PV_M34, 3, {[K]="X...........", [S]="........X...", [R]="x.x.x.x.x.x."}},
{BALADA, PV_M34, FILL, {[K]="X.....", [S]="x.xfxf"}},
{CINE, PV_M34, 0, {[K]="X...........", [TL]="X.....X.....", [TH]="...h.....h.."}},
{CINE, PV_M34, 1, {[K]="X...........", [TL]="X...x...x...", [TH]="..h...h...h."}},
{CINE, PV_M34, 2, {[K]="X...........", [TL]="xhxhxhxhxhxh", [TH]="....M...M..."}},
{CINE, PV_M34, 3, {[K]="X.......................", [TL]="X...........X.....X.....", [TH]="........h..."}},
{CINE, PV_M34, FILL, {[TH]="xfxf..", [TL]="....xF"}},
{JAZZ, PV_M34, 0, {[R]="x...x.x.x...", [H]="....x...x...", [K]="h...........", [S]="..........h."}},
{JAZZ, PV_M34, 1, {[S]="g...g.g.g...", [H]="....x...x...", [K]="h..........."}},
{JAZZ, PV_M34, 2, {[R]="x...x.x.x...", [H]="....x.......", [S]="......m.......h.......m.", [K]="h..........."}},
{JAZZ, PV_M34, 3, {[R]="x...x...x...", [H]="....x...x...", [S]="g.g.g.g.g.g."}},
{JAZZ, PV_M34, FILL, {[K]="....m.", [S]="..xfxX"}},
{NEOSOUL, PV_M34, 0, {[K]="X.....m.....", [S]="........X.h.", [H]="xgxgxgxgxgxg"}},
{NEOSOUL, PV_M34, 1, {[K]="X.........m.", [S]="....X.......", [C]="....f.......", [H]="x.x.x.x.x.x."}},
{NEOSOUL, PV_M34, 2, {[K]="X.....m.....", [C]="........X...", [S]="........f...", [H]="xgx.xgx.xgx."}},
{NEOSOUL, PV_M34, 3, {[K]="X.................m..m..", [S]="............X.........h.", [H]="xgxgxgxgxgxg"}},
{NEOSOUL, PV_M34, FILL, {[K]="X.....", [S]="..h.xX"}},

/* ================= 6/8 (dos pulsos de tres corcheas: 0 y 6) ================= */
{POP, PV_M68, 0, {[K]="X.........m.", [S]="......M.....", [C]="......s.....", [H]="x.x.x.x.x.x."}},
{POP, PV_M68, 1, {[K]="X...m.......", [S]="......X.....", [H]="X.x.x.X.x.x."}},
{POP, PV_M68, 2, {[K]="X.....X...m.", [S]="......X...h.", [H]="xhxhxhxhxhxh"}},
{POP, PV_M68, 3, {[K]="X.....m.....X...........", [S]="......X...........X...g.", [R]="m.m.m.m.m.m.", [H]="s.s.s.s.s.s."}},
{POP, PV_M68, FILL, {[S]="x.xf..", [TH]="....x.", [TL]=".....M"}},
{ROCK, PV_M68, 0, {[K]="X.......m...", [S]="......X.....", [H]="X.x.x.X.x.x."}},
{ROCK, PV_M68, 1, {[K]="X...x.......", [S]="......X.....", [H]="A.a.a.A.a.a.", [R]="F.f.f.F.f.f."}},
{ROCK, PV_M68, 2, {[K]="X.m.....m...", [S]="......X.....", [H]="xhxhxhxhxhxh"}},
{ROCK, PV_M68, 3, {[K]="X.....m.................", [S]="............X...........", [H]="x.x.x.x.x.x."}},
{ROCK, PV_M68, FILL, {[S]="xfxf..", [TL]="....xX"}},
{ALT, PV_M68, 0, {[K]="X...x.......", [S]="......X.....", [H]="xfxfxfxfxfxf"}},
{ALT, PV_M68, 1, {[K]="X.m.........", [S]="......X...h.", [H]="x.x.x.x.x.x."}},
{ALT, PV_M68, 2, {[K]="X.....X.....", [TL]="X.h.h.X.h.h.", [S]="......m....."}},
{ALT, PV_M68, 3, {[K]="X...........", [S]="......X.....", [R]="x.x.x.x.x.x.", [O]="..........f."}},
{ALT, PV_M68, FILL, {[TH]="xfx...", [TL]="...xfx"}},
{SHOE, PV_M68, 0, {[K]="X...........", [S]="......X.....", [R]="xqxqxqxqxqxq"}},
{SHOE, PV_M68, 1, {[K]="X...m.......", [S]="......X.....", [O]="m.m.m.m.m.m.", [H]="s.s.s.s.s.s."}},
{SHOE, PV_M68, 2, {[K]="X.....X.....", [S]="......X.....", [TL]="x.x.x.x.x.x.", [X]="f..........."}},
{SHOE, PV_M68, 3, {[K]="X...........m...........", [S]="............X...........", [R]="x.x.x.x.x.x."}},
{SHOE, PV_M68, FILL, {[TH]="xfx...", [TL]="...xfX"}},
{DREAM, PV_M68, 0, {[K]="X.........m.", [S]="......X.....", [H]="x.x.x.x.x.x."}},
{DREAM, PV_M68, 1, {[K]="X...m.......", [C]="......X.....", [S]="......f.....", [H]="x.x.x.x.x.x."}},
{DREAM, PV_M68, 2, {[K]="X.......m...", [S]="......X.....", [H]="xgxgxgxgxgxg"}},
{DREAM, PV_M68, 3, {[K]="X...........m...........", [S]="............X...........", [H]="x.....x....."}},
{DREAM, PV_M68, FILL, {[K]="X.....", [S]="..x.xf"}},
{BALADA, PV_M68, 0, {[K]="X...........", [S]="......M.....", [C]="......s.....", [H]="x.x.x.x.x.x."}},
{BALADA, PV_M68, 1, {[K]="X...m.......", [S]="......X.....", [R]="x.x.x.x.x.x."}},
{BALADA, PV_M68, 2, {[K]="X.........m.", [S]="......X...g.", [H]="xgxgxgxgxgxg"}},
{BALADA, PV_M68, 3, {[K]="X.......................", [S]="............X...........", [H]="x.x.x.x.x.x."}},
{BALADA, PV_M68, FILL, {[K]="X.....", [S]="x.xfxf"}},
{CINE, PV_M68, 0, {[K]="X...........", [TL]="X.....X.....", [TH]="...h.....h.."}},
{CINE, PV_M68, 1, {[K]="X.....m.....", [TL]="X.h.h.X.h.h."}},
{CINE, PV_M68, 2, {[K]="X.....X.....", [TL]="xhxhxhxhxhxh", [TH]="......M....."}},
{CINE, PV_M68, 3, {[K]="X.......................", [TL]="X...........X.....X.....", [TH]="......h....."}},
{CINE, PV_M68, FILL, {[TH]="xfxf..", [TL]="....xF"}},
/* jazz en 6/8: A campana afro (bembé, frase de dos compases) · B ride en corcheas · C escobillas · D balada */
{JAZZ, PV_M68, 0, {[R]="x...x...x.x...x...x...x.", [K]="X.....m.....", [H]="......x.....", [S]="..........h."}},
{JAZZ, PV_M68, 1, {[R]="x.x.x.x.x.x.", [K]="X.....X.....", [H]="......x.....", [S]="....h......."}},
{JAZZ, PV_M68, 2, {[S]="g.g.g.g.g.g.", [K]="X...........", [H]="......x....."}},
{JAZZ, PV_M68, 3, {[R]="x.x.x.x.x.x.", [H]="......x.....", [K]="h.....h.....", [S]="........h..."}},
{JAZZ, PV_M68, FILL, {[S]="x.xfxX"}},
{NEOSOUL, PV_M68, 0, {[K]="X.......m...", [S]="......X...h.", [H]="xgxgxgxgxgxg"}},
{NEOSOUL, PV_M68, 1, {[K]="X...m.......", [S]="......X.....", [C]="......f.....", [H]="x.x.x.x.x.x."}},
{NEOSOUL, PV_M68, 2, {[K]="X.......m...", [C]="......X.....", [S]="......f.....", [H]="xgx.xgx.xgx."}},
{NEOSOUL, PV_M68, 3, {[K]="X.........m.............", [S]="............X.........h.", [H]="x.x.x.x.x.x."}},
{NEOSOUL, PV_M68, FILL, {[S]="..h.xX"}},
};
#define NDP ((int)(sizeof DP / sizeof DP[0]))

static const uint8_t BAR[PV_NMETER] = {16, 12, 12};
int pv_meter_bar(int meter) { return BAR[meter >= 0 && meter < PV_NMETER ? meter : 0]; }
const char *pv_meter_name(int meter) { static const char *const N[PV_NMETER] = {"4/4", "3/4", "6/8"}; return N[meter >= 0 && meter < PV_NMETER ? meter : 0]; }

int pv_drum_count(void) { return NDS; }
static const dstyle *sty(int s) { return &DS[(s < 1 || s > NDS) ? 0 : s - 1]; }
const char *pv_drum_name(int s) { return s < 1 || s > NDS ? "sin batería" : DS[s - 1].name; }
int pv_drum_kit(int s) { return sty(s)->kit; }
int pv_drum_swing(int s) { return s < 1 || s > NDS ? 50 : DS[s - 1].swing; }
int pv_drum_swing_m(int s, int meter) { return meter == PV_M68 ? 50 : pv_drum_swing(s); }   /* 6/8: corcheas parejas */

static const dpat *find(int style, int meter, int var) {
    for (int i = 0; i < NDP; i++) if (DP[i].style == style && DP[i].meter == meter && DP[i].var == var) return &DP[i];
    return 0;
}
int pv_drum_avail(int style, int meter) { return style >= 1 && style <= NDS && find(style, meter, 0) != 0; }
int pv_drum_pattern(int style, int meter, int var, int voice, const char **out) {
    const dpat *P = find(style, meter, var);
    if (!P || voice < 0 || voice >= PV_NDV) { *out = 0; return 0; }
    *out = P->v[voice];
    int n = 0; if (P->v[voice]) while (P->v[voice][n]) n++;
    return n;
}

static uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h; }
static const uint8_t BASEV[PV_NDV] = {118, 108, 82, 86, 86, 104, 106, 100, 112};

/* fuerza de una casilla en una energía (0 media, 1 suave, 2 fuerte): 0 = no suena; 3 acento · 2 normal · 1 fantasma */
static int cell(char c, int e) {
    switch (c) {
    case 'X': return 3; case 'x': return 2; case 'g': return 1;
    case 'M': return e != 1 ? 3 : 0; case 'm': return e != 1 ? 2 : 0; case 'h': return e != 1 ? 1 : 0;
    case 'F': return e == 2 ? 3 : 0; case 'f': return e == 2 ? 2 : 0; case 'q': return e == 2 ? 1 : 0;
    case 'A': return e != 2 ? 3 : 0; case 'a': return e != 2 ? 2 : 0;
    case 'N': return e == 0 ? 3 : 0; case 'n': return e == 0 ? 2 : 0;
    case 'S': return e == 1 ? 3 : 0; case 's': return e == 1 ? 2 : 0;
    default: return 0;
    }
}

int pv_drum_hits(int style, int var, int lpos, int llen, int fill, int start, uint8_t *vel) { return pv_drum_hits_m(style, var, 0, PV_M44, lpos, llen, fill, start, vel); }
int pv_drum_hits_e(int style, int var, int energy, int lpos, int llen, int fill, int start, uint8_t *vel) { return pv_drum_hits_m(style, var, energy, PV_M44, lpos, llen, fill, start, vel); }
int pv_drum_hits_m(int style, int var, int energy, int meter, int lpos, int llen, int fill, int start, uint8_t *vel) {
    for (int i = 0; i < PV_NDV; i++) vel[i] = 0;
    if (style < 1 || style > NDS || lpos < 0) return 0;
    if (meter < 0 || meter >= PV_NMETER) meter = PV_M44;
    if (energy < 0 || energy > 2) energy = 0;
    const dpat *P = find(style, meter, var & 3);
    if (!P) return 0;
    const int bar = BAR[meter], half = bar / 2;
    int step = lpos % bar, two = (lpos / bar) & 1, fstep = -1;
    if (fill && llen >= bar && lpos >= llen - bar) { int f = lpos - (llen - bar); if (f >= half) fstep = f - half; }   /* relleno: segunda mitad del último compás */
    const dpat *F = fstep >= 0 ? find(style, meter, FILL) : 0;
    if (fstep >= 0 && !F) fstep = -1;
    int mask = 0;
    for (int v = 0; v < PV_NDV; v++) {
        const char *s = fstep >= 0 ? F->v[v] : P->v[v];
        int lvl = 0;
        if (s) {
            int n = 0; while (s[n]) n++;
            int at = fstep >= 0 ? fstep : (n >= 2 * bar ? step + two * bar : step);
            if (at < n) lvl = cell(s[at], energy);
        }
        if (!lvl) continue;
        int x = BASEV[v] * (lvl == 3 ? 100 : lvl == 2 ? 80 : 42) / 100;
        if (energy == 1) x = x * 80 / 100; else if (energy == 2) x = x * 110 / 100;
        uint32_t h = mix(0x51ED27u ^ ((uint32_t)style << 24) ^ ((uint32_t)v << 16) ^ (uint32_t)lpos);
        x += (int)(h % 9) - 4;                                   /* humanización pequeña y fija */
        if (x < 8) x = 8;
        if (x > 127) x = 127;
        vel[v] = (uint8_t)x; mask |= 1 << v;
    }
    if ((mask & (1 << PV_DV_OPEN)) && (mask & (1 << PV_DV_HAT))) { mask &= ~(1 << PV_DV_HAT); vel[PV_DV_HAT] = 0; }   /* el abierto ahoga al cerrado */
    if (start && sty(style)->crash && energy != 1) {
        vel[PV_DV_CRASH] = 112; mask |= 1 << PV_DV_CRASH;
        if (!vel[PV_DV_KICK]) { vel[PV_DV_KICK] = BASEV[PV_DV_KICK]; mask |= 1; }
    }
    return mask;
}
