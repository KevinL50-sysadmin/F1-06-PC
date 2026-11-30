// Pruebas del bloque puro de los controles personalizados (src/f1_overrides.cpp, entre F1CONTROLES-PURO-INICIO y
// -FIN): reasignacion de botones y cuando se conduce. Uso: bash scripts/probar-controles.sh
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "controles-puro.inc"
static int fallos = 0, pruebas = 0;
static void comprobar(bool c, const char *nombre) { ++pruebas; if (!c) { ++fallos; std::printf("FALLO: %s\n", nombre); } }
// 0 cruz,1 cuadrado,2 circulo,3 l1,4 r1,5 l2,6 r2,7 triangulo (bit 4 del byte 3, presion en el byte 12)
static void base(uint8_t *b) { std::memset(b, 0, 32); b[0]=0; b[1]=0x73; b[2]=0xFF; b[3]=0xFF; for (int i=4;i<8;++i) b[i]=0x80; b[20]=1; }
static void pulsar(uint8_t *b, int bit, int presion, uint8_t p) { b[3] &= (uint8_t)~(1u<<bit); b[presion]=p; }
// controles-en-pausa S5: una eleccion de 5 acciones de antes (sin boton_camara) con la camara en triangulo, asentada
struct E6 { int v[6]; operator const int *() const { return v; } };
static E6 con(const int (&e)[5]) { E6 r; for (int a = 0; a < 5; ++a) r.v[a] = e[a]; r.v[5] = 7; controles::asentarCamara(r.v); return r; }
int main()
{
    uint8_t b[32], o[32];
    const E6 def = con({0,1,6,5,4});
    // Defecto = identidad, con varios estados (todos los bits y presiones)
    for (int k = 0; k < 256; ++k) {
        base(b); b[2]=(uint8_t)(k*37); b[3]=(uint8_t)k; for (int i=8;i<20;++i) b[i]=(uint8_t)(k*7+i*13);
        std::memcpy(o,b,32); controles::reasignar(b, def);
        comprobar(std::memcmp(o,b,32)==0, "defecto: el informe no cambia");
    }
    // S1/S3: ACELERAR=r2, SUBIR MARCHA=cruz (intercambio)
    { const E6 e=con({6,1,0,5,4});
      base(b); pulsar(b,1,19,120); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==120, "r2 fisico -> cruz del juego con su presion");
      comprobar((b[3]&(1u<<1))!=0 && b[19]==0, "r2 del juego suelto (cruz fisica suelta)");
      base(b); pulsar(b,6,14,255); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<1))==0 && b[19]==255, "cruz fisica -> r2 del juego (subir marcha)");
      comprobar((b[3]&(1u<<6))!=0 && b[14]==0, "cruz del juego suelta");
      base(b); b[2]=0x12; b[4]=1;b[5]=2;b[6]=3;b[7]=4; for(int i=8;i<13;++i) b[i]=(uint8_t)(i*3); pulsar(b,1,19,50);
      std::memcpy(o,b,32); controles::reasignar(b,e);
      comprobar(std::memcmp(o,b,3)==0 && std::memcmp(o+4,b+4,9)==0 && std::memcmp(o+20,b+20,12)==0, "bytes ajenos intactos"); }
    // S3: ACELERAR=cuadrado, FRENAR=cruz
    { const E6 e=con({1,0,6,5,4});
      base(b); pulsar(b,7,15,200); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==200 && (b[3]&(1u<<7))!=0 && b[15]==0, "cuadrado fisico acelera con presion");
      base(b); pulsar(b,7,15,200); pulsar(b,6,14,30); controles::reasignar(b,e);
      comprobar((b[3]&0xC0)==0 && b[14]==200 && b[15]==30, "ambos: permutacion, no encadenado"); }
    // ○ asignado: MIRAR ATRAS=circulo
    { const E6 e=con({0,1,6,5,2});
      base(b); pulsar(b,5,13,90); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<3))==0 && b[18]==90, "circulo fisico -> r1 del juego con presion");
      comprobar((b[3]&(1u<<5))!=0 && b[13]==0, "circulo del juego suelto si esta asignado");
      base(b); pulsar(b,3,18,60); controles::reasignar(b,e);
      comprobar(b[3]==0xFF && b[18]==0, "r1 fisico sin accion: nada"); }
    // L1 asignado: SUBIR MARCHA=l1
    { const E6 e=con({0,1,3,5,4});
      base(b); pulsar(b,2,16,77); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<1))==0 && b[19]==77 && (b[3]&(1u<<2))!=0 && b[16]==0, "l1 fisico sube marcha; l1 del juego suelto");
      base(b); pulsar(b,1,19,99); controles::reasignar(b,e);
      comprobar(b[3]==0xFF && b[19]==0, "r2 fisico sin accion: nada"); }
    // ○ no asignado pasa
    { const E6 e=con({6,1,0,5,4});
      base(b); pulsar(b,5,13,44); pulsar(b,2,16,45); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<5))==0 && b[13]==44 && (b[3]&(1u<<2))==0 && b[16]==45, "circulo y l1 sin asignar pasan"); }
    // Triangulo sin asignar pasa tal cual (es la camara del juego)
    { const E6 e=con({6,1,0,5,4});
      base(b); pulsar(b,4,12,66); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==66, "triangulo sin asignar pasa con su presion");
      base(b); pulsar(b,4,12,66); std::memcpy(o,b,32); controles::reasignar(b,def);
      comprobar(std::memcmp(o,b,32)==0, "defecto: triangulo pulsado, el informe no cambia"); }
    // controles-en-carrera T3 (S2): MIRAR ATRAS=triangulo intercambia con R1 (la camara no se pierde)
    { const E6 e=con({0,1,6,5,7});
      base(b); pulsar(b,4,12,88); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<3))==0 && b[18]==88, "triangulo fisico -> r1 del juego (mirar atras) con presion");
      comprobar((b[3]&(1u<<4))!=0 && b[12]==0, "triangulo del juego suelto al pulsar triangulo fisico");
      base(b); pulsar(b,3,18,70); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==70, "r1 fisico -> triangulo del juego (camara) con presion");
      comprobar((b[3]&(1u<<3))!=0 && b[18]==0, "r1 del juego suelto al pulsar r1 fisico");
      base(b); pulsar(b,4,12,88); pulsar(b,3,18,70); controles::reasignar(b,e);
      comprobar((b[3]&0x18)==0 && b[18]==88 && b[12]==70, "triangulo y r1 a la vez: permutacion");
      base(b); pulsar(b,6,14,200); pulsar(b,5,13,40); pulsar(b,2,16,41); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==200 && (b[3]&(1u<<5))==0 && b[13]==40 && (b[3]&(1u<<2))==0 && b[16]==41,
                "mirar atras=triangulo: cruz, circulo y l1 intactos"); }
    // Esquema de la issue #2: ACELERAR r2, FRENAR l2, SUBIR cuadrado, BAJAR cruz, MIRAR ATRAS triangulo
    { const E6 e=con({6,5,1,0,7});
      base(b); pulsar(b,1,19,150); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==150 && (b[3]&(1u<<1))!=0 && b[19]==0, "issue #2: r2 acelera con presion");
      base(b); pulsar(b,0,17,80); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<7))==0 && b[15]==80 && (b[3]&(1u<<0))!=0 && b[17]==0, "issue #2: l2 frena con presion");
      base(b); pulsar(b,7,15,255); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<1))==0 && (b[3]&(1u<<7))!=0, "issue #2: cuadrado sube marcha");
      base(b); pulsar(b,6,14,255); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<0))==0 && (b[3]&(1u<<6))!=0, "issue #2: cruz baja marcha");
      base(b); pulsar(b,4,12,90); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<3))==0 && b[18]==90 && (b[3]&(1u<<4))!=0, "issue #2: triangulo mira atras");
      base(b); pulsar(b,3,18,91); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==91 && (b[3]&(1u<<3))!=0, "issue #2: r1 fisico hace de camara"); }
    // Triangulo con cadena: MIRAR ATRAS=triangulo y ACELERAR=r1 -> la camara va a la cruz fisica (la que queda libre)
    { const E6 e=con({4,1,6,5,7});
      base(b); pulsar(b,6,14,33); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==33 && (b[3]&(1u<<6))!=0 && b[14]==0, "cadena: cruz fisica -> triangulo del juego");
      base(b); pulsar(b,3,18,34); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==34 && (b[3]&(1u<<4))!=0 && b[12]==0, "cadena: r1 fisico acelera, sin camara"); }
    // Circulo y triangulo asignados: circulo del juego suelto, triangulo recibe el boton libre
    { const E6 e=con({0,1,6,2,7});
      base(b); pulsar(b,5,13,20); pulsar(b,4,12,21); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<0))==0 && b[17]==20 && (b[3]&(1u<<3))==0 && b[18]==21 && (b[3]&0x30)==0x30, "circulo baja, triangulo mira atras");
      base(b); pulsar(b,3,18,22); pulsar(b,0,17,23); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==22 && (b[3]&(1u<<5))!=0 && b[13]==0 && (b[3]&0x09)==0x09, "r1 fisico camara; l2 fisico nada"); }
    // controles-en-pausa S5: la migracion da a la camara el boton que queda libre (lo de hoy)
    { const E6 a=con({0,1,6,5,4}); comprobar(a.v[5]==7, "migracion: sin triangulo usado, camara en triangulo");
      const E6 m=con({0,1,6,5,7}); comprobar(m.v[5]==4, "migracion: mirar atras=triangulo, camara en r1");
      const E6 k=con({4,1,6,5,7}); comprobar(k.v[5]==0, "migracion: cadena, camara en cruz");
      const E6 i=con({6,5,1,0,7}); comprobar(i.v[5]==4, "migracion issue #2: camara en r1");
      int v[6]={0,1,6,5,2,7}; controles::asentarCamara(v); comprobar(v[5]==7 && v[4]==2, "sin choque: nada cambia");
      int w[6]={0,1,6,5,4,2}; controles::asentarCamara(w); comprobar(w[5]==2, "camara en circulo sin choque: se queda");
      int x[6]={0,0,6,5,4,7}; controles::asentarCamara(x); comprobar(x[5]==7 && x[1]==0, "conducir invalido: no toca la camara");
      int y[6]={2,1,6,5,4,2}; controles::asentarCamara(y); comprobar(y[5]==7, "camara choca y triangulo libre: triangulo"); }
    // controles-en-pausa S2: CAMARA como sexta accion, en cualquiera de los 8 botones
    { const int e[6]={0,1,6,5,4,2}; // CAMARA=circulo: triangulo del juego <- circulo fisico; triangulo fisico suelto
      base(b); pulsar(b,5,13,61); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==61 && (b[3]&(1u<<5))!=0 && b[13]==0, "camara=circulo: circulo fisico cambia la camara");
      base(b); pulsar(b,4,12,62); controles::reasignar(b,e);
      comprobar(b[3]==0xFF && b[12]==0, "camara=circulo: triangulo fisico sin accion"); }
    { const int e[6]={7,1,6,5,4,0}; // ACELERAR=triangulo, CAMARA=cruz (intercambio)
      base(b); pulsar(b,4,12,140); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<6))==0 && b[14]==140 && (b[3]&(1u<<4))!=0 && b[12]==0, "acelerar=triangulo con presion");
      base(b); pulsar(b,6,14,63); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==63 && (b[3]&(1u<<6))!=0 && b[14]==0, "camara=cruz: cruz fisica cambia la camara"); }
    { const int e[6]={0,1,6,5,4,3}; // CAMARA=l1, el resto de serie
      base(b); pulsar(b,2,16,64); controles::reasignar(b,e);
      comprobar((b[3]&(1u<<4))==0 && b[12]==64 && (b[3]&(1u<<2))!=0 && b[16]==0, "camara=l1"); }
    { const int e[6]={0,1,6,5,4,4}; // dos acciones en r1: invalida, sin cambios
      base(b); pulsar(b,3,18,10); std::memcpy(o,b,32); controles::reasignar(b,e);
      comprobar(std::memcmp(o,b,32)==0, "camara repetida: sin cambios"); }
    // controles-en-pausa S5: toda eleccion de 5 distinta, migrada, deja 6 botones distintos y no toca las 5
    { for (int c = 0; c < 32768; ++c) { int e5[5]; int x = c; bool ok = true;
        for (int a = 0; a < 5; ++a) { e5[a] = x % 8; x /= 8; for (int b = 0; b < a; ++b) ok = ok && e5[a] != e5[b]; }
        if (!ok) continue; E6 m; for (int a = 0; a < 5; ++a) m.v[a] = e5[a]; m.v[5] = 7; controles::asentarCamara(m.v);
        bool bien = true;
        for (int a = 0; a < 5; ++a) bien = bien && m.v[a] == e5[a];
        for (int a = 0; a < 6; ++a) for (int b = 0; b < a; ++b) bien = bien && m.v[a] != m.v[b];
        comprobar(bien, "migracion: 6 distintos y conduccion intacta"); } }
    // Eleccion invalida: sin cambios
    { const int e[6]={0,0,6,5,4,7}; const int f[6]={0,1,6,5,8,7};
      base(b); pulsar(b,7,15,10); std::memcpy(o,b,32); controles::reasignar(b,e); controles::reasignar(b,f);
      comprobar(std::memcmp(o,b,32)==0, "eleccion invalida: sin cambios"); }
    // Cuando se conduce (controles-en-carrera T2): valores medidos con PS2X_PAD_DEPURAR=1 en cada modo
    { using controles::Conduccion; using controles::activa;
      auto c = [](bool paso, uint32_t serv, uint32_t menu, uint32_t coche, uint32_t aviso) {
          Conduccion d; d.partida = true; d.pasoCarrera = paso; d.servidor = serv; d.menu = menu; d.coche = coche; d.aviso = aviso; return d; };
      comprobar(activa(c(true, 4, 0, 4, 0x25)), "carrera rapida en marcha: activa");
      comprobar(activa(c(false, 4, 0xFFFFFFFFu, 4, 0x25)), "fin de semana de GP en pista (paso 0, menu -1): activa");
      comprobar(activa(c(false, 4, 1, 4, 0x25)), "contrarreloj en pista (paso 0, menu 1): activa");
      comprobar(activa(c(false, 4, 0xFFFFFFFFu, 4, 0x16)), "GP con aviso informativo 0x16: activa");
      comprobar(!activa(c(true, 3, 0, 4, 0x25)), "pausa (servidor 3): inactiva");
      comprobar(!activa(c(false, 4, 0xFFFFFFFFu, 7, 0x12)), "garaje del GP (coche 7): inactiva");
      comprobar(!activa(c(true, 4, 0, 3, 0x11)), "parrilla de la carrera rapida (coche 3): inactiva");
      comprobar(!activa(c(true, 4, 0, 1, 0x25)), "tras CONTINUE de retirado (coche 1): inactiva");
      comprobar(!activa(c(true, 4, 0, 4, 15)), "aviso de descalificado que espera pulsacion: inactiva");
      Conduccion r = c(true, 4, 0, 4, 0x25); r.repeticion = 1; comprobar(!activa(r), "repeticion: inactiva");
      Conduccion f = c(true, 4, 0, 4, 0x25); f.foto = true; comprobar(!activa(f), "modo foto: inactiva");
      Conduccion p = c(true, 4, 0, 4, 0x25); p.partida = false; comprobar(!activa(p), "sin partida: inactiva"); }
    // controles-en-pausa S6: asignar pulsando. El boton pulsado pasa a la accion; la que lo tenia va a su boton del
    // juego si queda libre o, si no, al primero libre en el orden X, cuadrado, circulo, triangulo, L1, R1, L2, R2.
    { const bool nada[6] = {false, false, false, false, false, false};
      auto igual = [](const int *a, std::initializer_list<int> b) { int i = 0; for (int x : b) if (a[i++] != x) return false; return true; };
      int e[6] = {0,1,6,5,4,7}; // L8: ACELERAR y se pulsa cuadrado (de FRENAR): FRENAR pasa al primero libre, X
      comprobar(controles::asignarPulsando(e, 0, 1, nada) == 1 && igual(e, {1,0,6,5,4,7}), "S6: acelerar=cuadrado, frenar al primero libre (X)");
      int f[6] = {3,1,6,5,4,7}; // ACELERAR en L1 (X libre); FRENAR y se pulsa L1: ACELERAR vuelve a su X
      comprobar(controles::asignarPulsando(f, 1, 3, nada) == 0 && igual(f, {0,3,6,5,4,7}), "S6: la desplazada vuelve a su boton original libre");
      int g[6] = {0,1,6,5,4,7}; // CAMARA y se pulsa R1: MIRAR ATRAS (R1 ocupado) al primero libre: circulo
      comprobar(controles::asignarPulsando(g, 5, 4, nada) == 4 && igual(g, {0,1,6,5,2,4}), "S6: camara=r1, mirar atras a circulo");
      int h[6] = {0,1,6,5,2,3}; // X, cuadrado y circulo ocupados: triangulo va antes que L1
      comprobar(controles::asignarPulsando(h, 5, 1, nada) == 1 && igual(h, {0,7,6,5,2,1}), "S6: orden de los libres, triangulo antes que L1");
      int i[6] = {0,1,6,5,4,7};
      comprobar(controles::asignarPulsando(i, 0, 2, nada) == -1 && igual(i, {2,1,6,5,4,7}), "S6: boton libre, nadie se mueve");
      comprobar(controles::asignarPulsando(i, 0, 2, nada) == -1 && igual(i, {2,1,6,5,4,7}), "S6: su propio boton, nada cambia");
      const bool fijaFrenar[6] = {false, true, false, false, false, false};
      int j[6] = {0,1,6,5,4,7};
      comprobar(controles::asignarPulsando(j, 0, 1, fijaFrenar) == -2 && igual(j, {0,1,6,5,4,7}), "S6: la desplazada fija (variable): no cambia nada");
      comprobar(controles::asignarPulsando(j, 1, 2, fijaFrenar) == -2 && igual(j, {0,1,6,5,4,7}), "S6: la accion fija: no cambia nada");
      int k[6] = {0,0,6,5,4,7};
      comprobar(controles::asignarPulsando(k, 0, 2, nada) == -2 && igual(k, {0,0,6,5,4,7}), "S6: eleccion invalida: no cambia nada");
      int l[6] = {0,1,6,5,4,7};
      comprobar(controles::asignarPulsando(l, 6, 2, nada) == -2 && controles::asignarPulsando(l, -1, 2, nada) == -2 &&
                controles::asignarPulsando(l, 0, 8, nada) == -2 && controles::asignarPulsando(l, 0, -1, nada) == -2 &&
                igual(l, {0,1,6,5,4,7}), "S6: accion o boton fuera de rango: no cambia nada");
      // Toda eleccion valida, accion y boton: la accion tiene el boton, los 6 siguen distintos, solo se mueve la que
      // lo tenia, y a su original si queda libre o al primero libre en el orden.
      const int orden[8] = {0,1,2,7,3,4,5,6};
      int elecciones = 0, malas = 0;
      for (int c = 0; c < 262144; ++c) { int v[6]; int x = c; bool ok = true;
        for (int a = 0; a < 6; ++a) { v[a] = x % 8; x /= 8; for (int b = 0; b < a; ++b) ok = ok && v[a] != v[b]; }
        if (!ok) continue; ++elecciones;
        for (int a = 0; a < 6; ++a) for (int bt = 0; bt < 8; ++bt) {
          int w[6]; std::memcpy(w, v, sizeof(w)); int otra = -1;
          for (int o2 = 0; o2 < 6; ++o2) if (o2 != a && v[o2] == bt) otra = o2;
          const int r = controles::asignarPulsando(w, a, bt, nada);
          bool bien = r == otra && w[a] == bt;
          for (int p = 0; p < 6; ++p) for (int q = 0; q < p; ++q) bien = bien && w[p] != w[q];
          for (int p = 0; p < 6; ++p) if (p != a && p != otra) bien = bien && w[p] == v[p];
          if (otra >= 0) {
            auto libre = [&](int boton) { for (int p = 0; p < 6; ++p) if (p != otra && w[p] == boton) return false; return true; };
            int esperado = controles::kBotonDelJuego[otra];
            if (!libre(esperado)) for (int o3 = 0; o3 < 8; ++o3) if (libre(orden[o3])) { esperado = orden[o3]; break; }
            bien = bien && w[otra] == esperado; }
          if (!bien) ++malas; } }
      comprobar(elecciones == 20160 && malas == 0, "S6: exhaustivo (20160 elecciones x 6 acciones x 8 botones)"); }
    // S6: la espera de la fila. Bits de pulsados: 0-7 los botones (0 cruz ... 7 triangulo), 8 START; mascara 0x3FF =
    // todo oculto al menu (botones, START, cruceta y sticks).
    { using controles::Captura; using controles::empezarCaptura; using controles::pasoCaptura;
      Captura c; empezarCaptura(c, 0, 10.0);
      comprobar(c.estado == 1 && c.accion == 0, "espera: empieza esperando");
      comprobar(pasoCaptura(c, 0, 0x001, 10.1) == 0x3FF && c.estado == 1, "espera: X aun pulsado (el que la abrio) no cuenta y se oculta");
      comprobar(pasoCaptura(c, 0, 0x003, 10.2) == 0x3FF && c.estado == 1, "espera: sin soltar antes, otro boton no cuenta");
      comprobar(pasoCaptura(c, 0, 0x000, 10.3) == 0x3FF && c.estado == 1, "espera: suelto, sigue esperando y oculto");
      comprobar(pasoCaptura(c, 0, 0x010, 10.4) == 0x010 && c.estado == 2 && c.boton == 4, "espera: R1 pulsado queda elegido y oculto");
      comprobar(pasoCaptura(c, 0, 0x011, 10.5) == 0x010, "espera: R1 sigue oculto mientras se mantiene; X nuevo pasa");
      comprobar(pasoCaptura(c, 0, 0x001, 10.6) == 0x000, "espera: R1 soltado, nada oculto");
      comprobar(pasoCaptura(c, 0, 0x010, 10.7) == 0x000 && c.estado == 2, "espera: despues, R1 llega al menu");
      Captura d; empezarCaptura(d, 3, 20.0); pasoCaptura(d, 0, 0x000, 20.1);
      comprobar(pasoCaptura(d, 0, 0x101, 20.2) == 0x101 && d.estado == 3 && d.boton == -1, "espera: START cancela (y se oculta)");
      comprobar(pasoCaptura(d, 0, 0x000, 20.3) == 0x000, "espera: START soltado");
      Captura t; empezarCaptura(t, 1, 30.0); pasoCaptura(t, 0, 0x000, 30.1);
      comprobar(pasoCaptura(t, 0, 0x000, 34.9) == 0x3FF && t.estado == 1, "espera: a los 4,9 s sigue");
      comprobar(pasoCaptura(t, 0, 0x000, 35.0) == 0x000 && t.estado == 3, "espera: a los 5 s se cancela");
      Captura u; empezarCaptura(u, 2, 40.0);
      comprobar(pasoCaptura(u, 1, 0x000, 40.1) == 0x3FF && pasoCaptura(u, 0, 0x020, 40.1) == 0x3FF && u.estado == 1,
                "espera: cada mando suelta por su cuenta");
      comprobar(pasoCaptura(u, 1, 0x080, 40.2) == 0x080 && u.estado == 2 && u.boton == 7, "espera: triangulo del mando 2");
      comprobar(pasoCaptura(u, 0, 0x020, 40.3) == 0x020 && pasoCaptura(u, 0, 0x000, 40.4) == 0x000,
                "espera: lo que el otro mando tenia pulsado al acabar no llega hasta soltarlo");
      Captura z; comprobar(pasoCaptura(z, 0, 0x0FF, 1.0) == 0x000 && z.estado == 0, "sin espera: no oculta nada"); }
    // S6: leer y ocultar los botones en el informe
    { base(b); pulsar(b,4,12,90); pulsar(b,3,18,91); b[2] &= (uint8_t)~0x08u;
      comprobar(controles::pulsadosDe(b) == (0x080 | 0x010 | 0x100), "pulsados: triangulo, r1 y START");
      base(b); pulsar(b,4,12,90); pulsar(b,6,14,91); b[2] = 0x00; b[4]=1; b[5]=2; b[6]=3; b[7]=4; b[8]=50; b[11]=51;
      controles::ocultar(b, 0x3FF);
      comprobar(b[3] == 0xFF && b[2] == 0xF8 && b[12] == 0 && b[14] == 0 && b[8] == 0 && b[11] == 0 &&
                b[4] == 0x80 && b[5] == 0x80 && b[6] == 0x80 && b[7] == 0x80, "ocultar todo: botones, START, cruceta y sticks");
      base(b); pulsar(b,4,12,90); pulsar(b,6,14,91); b[2] = 0x00; b[6] = 3;
      controles::ocultar(b, 0x080);
      comprobar(b[3] == 0xBF && b[12] == 0 && b[14] == 91 && b[2] == 0x00 && b[6] == 3, "ocultar triangulo: solo el"); }
    std::printf("pruebas=%d fallos=%d\n", pruebas, fallos);
    return fallos ? 1 : 0;
}
