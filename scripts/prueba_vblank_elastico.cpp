// Prueba del VBLANK elastico (parche 0106) y su arreglo de rendimiento-multinucleo T7 (src/f1_vblank_elastico.h), sin
// el juego. Compilar y ejecutar desde la raiz (con entorno.cmd), o build\rend-t7\prueba-vblank.cmd <nombre>:
//   cl /nologo /EHsc /std:c++20 /O2 /Fe:build\rend-t7\prueba_vblank_elastico.exe /Fo:build\rend-t7\ scripts\prueba_vblank_elastico.cpp
//   build\rend-t7\prueba_vblank_elastico.exe
#include "../src/f1_vblank_elastico.h"

#include <cstdio>
#include <initializer_list>

namespace
{
    int g_fallos = 0, g_comprobaciones = 0;

    void comprobar(bool ok, const char *caso)
    {
        ++g_comprobaciones;
        if (!ok)
        {
            ++g_fallos;
            std::printf("FALLO: %s\n", caso);
        }
    }

    // Un fotograma lento que pasa un VBLANK esperando la lista (func_2D5560 con el contador en 12) y despues uno rapido
    // (WaitSema con el contador todavia en 12): devuelve si el segundo se salta la espera.
    bool segundoSeSalta(int modoAb, bool asincrono)
    {
        f1vblank::Elastico e;
        e.alDespertar = 10u;
        const bool primero = e.saltar(10u); // fotograma a tiempo: espera y despierta con el VBLANK 11
        comprobar(!primero && e.alDespertar == 11u, "un fotograma a tiempo espera al VBLANK siguiente");
        e.sinEsperar(12u, f1vblank::anotarSinEsperar(modoAb, asincrono)); // paso el VBLANK 12 esperando la lista
        return e.saltar(12u);
    }
}

int main()
{
    // La regla: el camino sin espera se anota siempre, salvo en el modo A/B 192 sin el trabajador (como antes).
    comprobar(f1vblank::anotarSinEsperar(0, false), "modo 0 sin trabajador: func_2D5560 cuenta como despertar");
    comprobar(f1vblank::anotarSinEsperar(0, true), "modo 0 con trabajador: func_2D5560 cuenta como despertar");
    comprobar(!f1vblank::anotarSinEsperar(f1vblank::kModoAntes, false), "modo 192 sin trabajador: como antes, no");
    comprobar(f1vblank::anotarSinEsperar(f1vblank::kModoAntes, true), "modo 192 con trabajador: como el 0243, si");
    comprobar(f1vblank::anotarSinEsperar(191, false), "otros modos A/B: como el modo 0");

    // El fallo de base: tras func_2D5560, un fotograma sin VBLANK no debe saltarse su espera (dos en un VBLANK).
    comprobar(!segundoSeSalta(0, false), "modo 0 (sincrono): el fotograma rapido espera al VBLANK");
    comprobar(!segundoSeSalta(0, true), "modo 0 (asincrono): el fotograma rapido espera al VBLANK");
    comprobar(segundoSeSalta(f1vblank::kModoAntes, false), "modo 192 (sincrono): reproduce el salto de antes");

    // El elastico sigue funcionando: si pasa un VBLANK en la logica tras func_2D5560, el fotograma tardio no espera.
    {
        f1vblank::Elastico e;
        e.sinEsperar(12u, true);
        comprobar(e.saltar(13u), "tras func_2D5560, un fotograma que llega tarde no espera");
        comprobar(e.alDespertar == 13u && e.saltadas == 1u, "y se anota como despertar en el VBLANK 13");
        comprobar(!e.saltar(13u), "el siguiente, si no pasa otro VBLANK, espera");
    }

    // Fotogramas rapidos: dos finales con el mismo contador de VBLANK.
    {
        f1vblank::Rapidos r;
        for (const uint32_t c : {1u, 2u, 2u, 3u, 5u, 5u, 5u})
            r.fin(c);
        comprobar(r.cuenta == 3u, "rapidos: 2,2 y 5,5,5 son tres fotogramas de mas en su VBLANK");
        f1vblank::Rapidos solo;
        solo.fin(7u);
        comprobar(solo.cuenta == 0u, "rapidos: el primer fotograma no cuenta");
    }

    std::printf("%d comprobaciones, %d fallos\n", g_comprobaciones, g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
