// VBLANK elastico (parche 0106) y su arreglo de rendimiento-multinucleo T7 (odd/tasks/rendimiento-multinucleo.md):
// la regla, sin el juego, para src/f1_overrides.cpp y scripts/prueba_vblank_elastico.cpp.
//
// El juego cierra cada fotograma en func_143BF8: lee el contador de VBLANK de su manejador (0x404FF4) en 0x143c2c,
// espera a que se acabe de dibujar (func_2D5390), lanza la lista nueva y en 0x143c90 mira el contador otra vez: si no ha
// cambiado espera al VBLANK siguiente con WaitSema (func_2D5538); si ha cambiado (paso un VBLANK mientras esperaba la
// lista) sigue sin esperar por func_2D5560. El VBLANK elastico se salta el WaitSema si ya ha pasado un VBLANK desde que
// el juego "desperto" la ultima vez (el fotograma llega tarde: como un emulador que no da abasto).
//
// Fallo de base (0106, L16): el camino de func_2D5560 no pasaba por WaitSema y no se anotaba como despertar, asi que el
// fotograma siguiente comparaba con un despertar viejo y se saltaba tambien su espera aunque no hubiera pasado ningun
// VBLANK: dos fotogramas en el mismo VBLANK (rafagas por encima de 50/s). El parche 0243 lo anotaba solo con el
// trabajador asincrono; desde T7 se anota siempre. Modo A/B 192: como antes de T7 (solo con el trabajador).
#ifndef F1_VBLANK_ELASTICO_H
#define F1_VBLANK_ELASTICO_H

#include <cstdint>

namespace f1vblank
{
    constexpr int kModoAntes = 192; // F1_AB_MODO=192: el camino de func_2D5560 se anota solo con el trabajador

    // Si el camino sin espera (func_2D5560) cuenta como despertar del juego.
    inline bool anotarSinEsperar(int modoAb, bool asincrono)
    {
        return asincrono || modoAb != kModoAntes;
    }

    struct Elastico
    {
        uint32_t alDespertar = 0u; // contador de VBLANK del juego cuando desperto por ultima vez
        uint64_t saltadas = 0u;

        // WaitSema del semaforo del VBLANK con el contador del juego `contador`: true = no esperar (ya ha pasado un
        // VBLANK desde el ultimo despertar); false = esperar al VBLANK siguiente.
        bool saltar(uint32_t contador)
        {
            if (contador != alDespertar)
            {
                alDespertar = contador;
                ++saltadas;
                return true;
            }
            alDespertar = contador + 1u; // despertara con el VBLANK siguiente
            return false;
        }

        // func_2D5560: el juego sigue sin esperar al VBLANK (paso uno mientras esperaba la lista).
        void sinEsperar(uint32_t contador, bool anotar)
        {
            if (anotar)
                alDespertar = contador;
        }
    };

    // Fotogramas "rapidos": los que acaban (entrada a func_143BF8) con el mismo contador de VBLANK que el anterior, es
    // decir, dos fotogramas en un periodo de VBLANK (por encima de 50/s en ese instante). En la PS2, 0.
    struct Rapidos
    {
        uint32_t ultimo = 0u;
        bool hay = false;
        uint64_t cuenta = 0u;

        void fin(uint32_t contador)
        {
            if (hay && contador == ultimo)
                ++cuenta;
            ultimo = contador;
            hay = true;
        }
    };
}

#endif
