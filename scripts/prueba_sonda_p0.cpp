// Prueba de la sonda P0 (odd/tasks/rendimiento-multinucleo.md T2): la cuenta por fotograma de src/f1_sonda_p0.h,
// sin el juego. Compilar y ejecutar desde la raiz (con entorno.cmd):
//   cl /nologo /EHsc /std:c++20 /O2 /Fe:build\rend-p0\prueba_sonda_p0.exe /Fo:build\rend-p0\ scripts\prueba_sonda_p0.cpp
//   build\rend-p0\prueba_sonda_p0.exe
#include "../src/f1_sonda_p0.h"

#include <cstdio>
#include <string>

namespace
{
    int g_fallos = 0;

    void contiene(const std::string &texto, const char *trozo, const char *caso)
    {
        if (texto.find(trozo) == std::string::npos)
        {
            ++g_fallos;
            std::printf("FALLO [%s]: falta \"%s\" en\n  %s\n", caso, trozo, texto.c_str());
        }
    }

    f1sonda::Marca m(uint64_t ciclos, uint64_t tsc, uint64_t vu1Ns = 0, uint64_t disp = 0, uint64_t dispVu1Ns = 0)
    {
        f1sonda::Marca r;
        r.ciclos = ciclos;
        r.tsc = tsc;
        r.vu1Ns = vu1Ns;
        r.dispCiclos = disp;
        r.dispVu1Ns = dispVu1Ns;
        return r;
    }

    const char *const kNombres[f1sonda::Sonda::kFunciones] = {"2D55E8", "2CB0B8", "2CAFD0"};
    // 1000 ciclos y 1000 tics del TSC por ms: las cifras de la prueba se leen directamente en microsegundos.
    const f1sonda::Unidades kU{1000.0, 1000.0};
}

int main()
{
    {
        // Un fotograma entero: lanzar (2 ms, 1 ms de VU1), ventana de 10 ms de CPU (12 de reloj) con 4 ms en
        // funciones de dispositivo (de ellos 3 de VU1) y 1 ms de VU1 fuera de ellas, espera de 3 ms (5 de reloj, 2 de
        // VU1), y vuelta a lanzar: el fotograma son 15 ms de CPU.
        f1sonda::Sonda s;
        s.lanzarEntra(m(0, 0));
        s.lanzarSale(m(2000, 2000, 1000000));
        s.irq(0x9000, m(3000, 3000));
        s.irq(0x9000, m(4000, 4000));
        s.dispositivo(2);
        s.finGif();
        s.esperaEntra(m(12000, 14000, 5000000, 4000, 3000000), 0x002D5398u);
        s.dispositivo(0); // fuera de la ventana
        // El fin del paquete (0x1000) llega 2 ms de CPU despues de entrar a esperar (3 de reloj, 1,5 de VU1); desde ahi
        // hasta el siguiente lanzamiento queda 1 ms (15 - 2 - 10 - 2), de VU1 0,5 (7 - 1 - 4 - 1,5).
        s.irq(0x1000, m(14000, 17000, 6500000, 4000, 3000000));
        s.irq(0x1000, m(14500, 18000, 6600000, 4000, 3000000)); // otro fin: solo cuenta el primero
        s.esperaSale(m(15000, 19000, 7000000, 4000, 3000000));
        s.lanzarEntra(m(15000, 19000, 7000000, 4000, 3000000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "fot=1 ", "entero");
        contiene(t, "sinEspera=0 ", "entero");
        contiene(t, "ventana_ms=10.00/10.00/10.00/10.00 ", "entero");
        // EE solo: 10 - 4 (dispositivos) - (4 - 3) (VU1 fuera de ellos) = 5.
        contiene(t, "ventanaEE_ms=5.00/5.00/5.00/5.00 ", "entero");
        contiene(t, "ventanaVu1_ms=4.00 ", "entero");
        contiene(t, "ventanaDisp_ms=4.00 ", "entero");
        contiene(t, "ventanaReloj_ms=12.00 ", "entero");
        contiene(t, "lanzar_ms=2.00 ", "entero");
        contiene(t, "lanzarVu1_ms=1.00 ", "entero");
        contiene(t, "espera_ms=3.00 ", "entero");
        contiene(t, "esperaReloj_ms=5.00 ", "entero");
        contiene(t, "esperaVu1_ms=2.00 ", "entero");
        contiene(t, "fot_ms=15.00 ", "entero");
        contiene(t, "fotReloj_ms=19.00 ", "entero");
        contiene(t, "fotVu1_ms=7.00/7.00/7.00/7.00 ", "entero");
        // Lo que se llevaria P1 (dispositivos + VU1 fuera de ellos): 4 + (7 - 3) = 8; EE solo 15 - 8 = 7.
        contiene(t, "fotDispVu1_ms=8.00/8.00/8.00/8.00 ", "entero");
        contiene(t, "fotEE_ms=7.00/7.00/7.00/7.00 ", "entero");
        contiene(t, "hastaFin_ms=2.00/2.00/2.00/2.00 ", "entero");
        contiene(t, "hastaFinVu1_ms=1.50 ", "entero");
        contiene(t, "hastaFinReloj_ms=3.00 ", "entero");
        contiene(t, "tras_ms=1.00/1.00/1.00/1.00 ", "entero");
        contiene(t, "trasVu1_ms=0.50 ", "entero");
        contiene(t, "conFin=1 ", "entero");
        contiene(t, "9000/paq=1.00 ", "entero");
        contiene(t, "1000/fot=2.00 ", "entero");
        contiene(t, "otras/fot=0.00 ", "entero");
        contiene(t, "finGif/fot=1.00 ", "entero");
        contiene(t, "dispVentana/fot=1.00 ", "entero");
        contiene(t, "dispFuera/fot=1.00 ", "entero");
        contiene(t, "ra=0x2d5398:100% ", "entero");
        contiene(t, "funcs=2D55E8:0.00/1.00,2CAFD0:1.00/0.00", "entero");
        // El informe olvida lo resumido.
        const std::string t2 = s.informe(kU, kNombres);
        contiene(t2, "fot=0 ", "olvida");
    }
    {
        // Lanzar dos veces sin esperar: la ventana no se cierra y no cuenta; el segundo fotograma si.
        f1sonda::Sonda s;
        s.lanzarEntra(m(0, 0));
        s.lanzarSale(m(1000, 1000));
        s.lanzarEntra(m(9000, 9000));
        s.lanzarSale(m(10000, 10000));
        s.esperaEntra(m(16000, 16000), 0x00235130u);
        s.esperaSale(m(17000, 17000));
        s.lanzarEntra(m(20000, 20000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "fot=2 ", "sin espera");
        contiene(t, "sinEspera=1 ", "sin espera");
        contiene(t, "ventanas=1 ", "sin espera");
        contiene(t, "ventana_ms=6.00/6.00/6.00/6.00 ", "sin espera");
        contiene(t, "ra=0x235130:100% ", "sin espera");
    }
    {
        // Solo la primera espera tras lanzar cierra la ventana; las siguientes suman a la espera; una espera dentro
        // de otra no cuenta dos veces.
        f1sonda::Sonda s;
        s.lanzarEntra(m(0, 0));
        s.lanzarSale(m(1000, 1000));
        s.esperaEntra(m(3000, 3000), 0x00235130u);
        s.esperaEntra(m(3500, 3500), 0x00111111u);
        s.esperaSale(m(3600, 3600));
        s.esperaSale(m(4000, 4000));
        s.esperaEntra(m(8000, 8000), 0x002D5398u);
        s.esperaSale(m(9000, 9000));
        s.lanzarEntra(m(10000, 10000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "ventana_ms=2.00/2.00/2.00/2.00 ", "dos esperas");
        contiene(t, "espera_ms=2.00 ", "dos esperas");
        contiene(t, "esperas/fot=2.00 ", "dos esperas");
        contiene(t, "ra=0x235130:100% ", "dos esperas");
    }
    {
        // Media, mediana, p10 y p90 de 10 ventanas de 1..10 ms (indices por redondeo hacia abajo: p10 = 2, p90 = 10).
        f1sonda::Sonda s;
        uint64_t c = 0;
        for (int i = 1; i <= 10; ++i)
        {
            s.lanzarEntra(m(c, c));
            s.lanzarSale(m(c, c));
            c += static_cast<uint64_t>(i) * 1000u;
            s.esperaEntra(m(c, c), 0x002D5398u);
            s.esperaSale(m(c, c));
        }
        s.lanzarEntra(m(c, c));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "fot=10 ", "percentiles");
        contiene(t, "ventana_ms=5.50/6.00/2.00/10.00 ", "percentiles");
    }
    {
        // Una vuelta de lanzar o de esperar sin su entrada (el planificador deshizo la pila) no cuenta.
        f1sonda::Sonda s;
        s.lanzarSale(m(500, 500));
        s.esperaSale(m(600, 600));
        s.lanzarEntra(m(1000, 1000));
        s.lanzarSale(m(2000, 2000));
        s.esperaEntra(m(5000, 5000), 0x002D5398u);
        s.esperaSale(m(6000, 6000));
        s.lanzarEntra(m(8000, 8000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "fot=1 ", "huerfanas");
        contiene(t, "ventana_ms=3.00/3.00/3.00/3.00 ", "huerfanas");
        contiene(t, "fot_ms=7.00 ", "huerfanas");
    }
    {
        // El fin del paquete antes de entrar a esperar (la VU1 acabo dentro de la ventana): no hay hastaFin.
        f1sonda::Sonda s;
        s.lanzarEntra(m(0, 0));
        s.lanzarSale(m(1000, 1000));
        s.irq(0x1000, m(2000, 2000));
        s.esperaEntra(m(3000, 3000), 0x002D5398u);
        s.esperaSale(m(3100, 3100));
        s.lanzarEntra(m(5000, 5000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "conFin=0 ", "fin en ventana");
        contiene(t, "finEnVentana=1 ", "fin en ventana");
    }
    {
        // descartar (la sonda deja de medir en una ventana del modo 188): el fotograma a medias no cuenta y una espera
        // abierta tampoco; el siguiente fotograma entero si.
        f1sonda::Sonda s;
        s.lanzarEntra(m(0, 0));
        s.lanzarSale(m(1000, 1000));
        s.esperaEntra(m(2000, 2000), 0x002D5398u);
        s.descartar();
        s.esperaSale(m(50000, 50000));
        s.lanzarEntra(m(60000, 60000));
        s.lanzarSale(m(61000, 61000));
        s.esperaEntra(m(65000, 65000), 0x002D5398u);
        s.esperaSale(m(66000, 66000));
        s.lanzarEntra(m(70000, 70000));
        const std::string t = s.informe(kU, kNombres);
        contiene(t, "fot=1 ", "descartar");
        contiene(t, "ventana_ms=4.00/4.00/4.00/4.00 ", "descartar");
        contiene(t, "espera_ms=1.00 ", "descartar");
        contiene(t, "fot_ms=10.00 ", "descartar");
    }
    std::printf(g_fallos == 0 ? "prueba_sonda_p0: todo bien\n" : "prueba_sonda_p0: %d fallos\n", g_fallos);
    return g_fallos == 0 ? 0 : 1;
}
