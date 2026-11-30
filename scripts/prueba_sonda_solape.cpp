// Prueba de la sonda del solape (odd/tasks/rendimiento-multinucleo.md T6, paso 1): la clasificacion de los accesos del
// EE a dispositivos y la cuenta por ventana de src/f1_sonda_solape.h, sin el juego. Compilar y ejecutar desde la raiz
// (con entorno.cmd):
//   cl /nologo /EHsc /std:c++20 /O2 /Fe:build\rend-solape\prueba_sonda_solape.exe /Fo:build\rend-solape\ scripts\prueba_sonda_solape.cpp
//   build\rend-solape\prueba_sonda_solape.exe
#include "../src/f1_sonda_solape.h"

#include <cstdio>
#include <string>

namespace
{
    int g_fallos = 0;
    int g_casos = 0;

    void contiene(const std::string &texto, const char *trozo, const char *caso)
    {
        ++g_casos;
        if (texto.find(trozo) == std::string::npos)
        {
            ++g_fallos;
            std::printf("FALLO [%s]: falta \"%s\" en\n  %s\n", caso, trozo, texto.c_str());
        }
    }

    void clase(uint32_t dir, bool escritura, uint32_t valor, f1solape::Clase c, f1solape::Grupo g, const char *caso)
    {
        ++g_casos;
        const f1solape::Tipo t = f1solape::clasificar(dir, escritura, valor);
        if (t.clase != c || t.grupo != g)
        {
            ++g_fallos;
            std::printf("FALLO [%s]: 0x%08x %s -> %s/%d, se esperaba %s/%d\n", caso, dir, escritura ? "w" : "r",
                        f1solape::nombre(t.clase), static_cast<int>(t.grupo), f1solape::nombre(c), static_cast<int>(g));
        }
    }

    // 1000 tics del TSC por ms: las cifras de la prueba se leen en microsegundos.
    constexpr double kTicsPorMs = 1000.0;
}

int main()
{
    using f1solape::Clase;
    using f1solape::Grupo;
    // Clasificacion (diseno A de L12): lo que haria esperar al EE al trabajador, lo que va a la cola FIFO del trabajador
    // (escrituras de D1/D2 y la reanudacion STC del VIF1) y lo que no toca el trabajador.
    clase(0x12000070u, true, 0, Clase::GsPantalla, Grupo::Sincroniza, "DISPFB1");
    clase(0x12000000u, true, 0, Clase::GsPantalla, Grupo::Sincroniza, "PMODE");
    clase(0x12001000u, false, 0, Clase::GsCsr, Grupo::Sincroniza, "CSR leer");
    clase(0x12001000u, true, 2, Clase::GsCsr, Grupo::Sincroniza, "CSR FINISH");
    clase(0x12001010u, true, 0, Clase::GsOtro, Grupo::Sincroniza, "IMR");
    clase(0x10003020u, false, 0, Clase::Gif, Grupo::Sincroniza, "GIF_STAT");
    clase(0x10003C00u, false, 0, Clase::Vif1Lee, Grupo::Sincroniza, "VIF1_STAT");
    clase(0x10003C10u, true, 8, Clase::Vif1Fbrst, Grupo::Cola, "VIF1_FBRST STC");
    clase(0x10003C10u, true, 1, Clase::Vif1Otro, Grupo::Sincroniza, "VIF1_FBRST RST");
    clase(0x10003C30u, true, 0, Clase::Vif1Otro, Grupo::Sincroniza, "VIF1 escribir otro");
    clase(0x10005000u, true, 0, Clase::Vif1Fifo, Grupo::Sincroniza, "VIF1_FIFO");
    clase(0x10006000u, true, 0, Clase::Gif, Grupo::Sincroniza, "GIF_FIFO");
    clase(0x10009000u, false, 0, Clase::D1Lee, Grupo::Sincroniza, "D1_CHCR leer");
    clase(0x10009000u, true, 0x145, Clase::D1Escribe, Grupo::Cola, "D1_CHCR lanzar");
    clase(0x10009030u, true, 0, Clase::D1Escribe, Grupo::Cola, "D1_TADR");
    clase(0x1000A000u, false, 0, Clase::D2Lee, Grupo::Sincroniza, "D2_CHCR leer");
    clase(0x1000A000u, true, 0x105, Clase::D2Escribe, Grupo::Cola, "D2_CHCR lanzar");
    clase(0x1100C000u, false, 0, Clase::Vu1Mem, Grupo::Sincroniza, "VU1 datos");
    clase(0x11008000u, true, 0, Clase::Vu1Mem, Grupo::Sincroniza, "VU1 codigo");
    clase(0x1000E010u, false, 0, Clase::Dstat, Grupo::Libre, "D_STAT");
    clase(0x1000E010u, true, 4, Clase::Dstat, Grupo::Libre, "D_STAT acuse");
    clase(0x1000E000u, true, 0, Clase::DmacOtro, Grupo::Libre, "D_CTRL");
    clase(0x1000F520u, false, 0, Clase::DmacOtro, Grupo::Libre, "D_ENABLER");
    clase(0x1000D000u, false, 0, Clase::Spr, Grupo::Libre, "D8 CHCR");
    clase(0x1000D400u, true, 0, Clase::Spr, Grupo::Libre, "D9 CHCR");
    clase(0x70000010u, false, 0, Clase::Spr, Grupo::Libre, "scratchpad");
    clase(0x10000000u, false, 0, Clase::Temporizador, Grupo::Libre, "T0_COUNT");
    clase(0x10001800u, false, 0, Clase::Temporizador, Grupo::Libre, "T3_COUNT");
    clase(0x1000F000u, true, 0, Clase::Intc, Grupo::Libre, "INTC_STAT");
    clase(0x1000F010u, false, 0, Clase::Intc, Grupo::Libre, "INTC_MASK");
    clase(0x11000000u, true, 0, Clase::Vu0, Grupo::Libre, "VU0 codigo");
    clase(0x11004000u, false, 0, Clase::Vu0, Grupo::Libre, "VU0 datos");
    clase(0x10003800u, false, 0, Clase::Vu0, Grupo::Libre, "VIF0_STAT");
    clase(0x10004000u, true, 0, Clase::Vu0, Grupo::Libre, "VIF0_FIFO");
    clase(0x10008000u, true, 0, Clase::Vu0, Grupo::Libre, "D0 (VIF0)");
    clase(0x1000F200u, false, 0, Clase::Otro, Grupo::Libre, "SIF");
    clase(0xB2000070u, true, 0, Clase::GsPantalla, Grupo::Sincroniza, "DISPFB1 por KSEG1");
    clase(0xB0009000u, false, 0, Clase::D1Lee, Grupo::Sincroniza, "D1 por KSEG1");
    {
        ++g_casos;
        const f1solape::Tipo a = f1solape::clasificarSyscall(0x71u), b = f1solape::clasificarSyscall(0x12u);
        if (a.clase != Clase::SyscallGs || a.grupo != Grupo::Sincroniza || b.clase != Clase::Syscall ||
            b.grupo != Grupo::Libre)
        {
            ++g_fallos;
            std::printf("FALLO [syscalls]: GsPutIMR %s/%d, AddDmacHandler %s/%d\n", f1solape::nombre(a.clase),
                        static_cast<int>(a.grupo), f1solape::nombre(b.clase), static_cast<int>(b.grupo));
        }
    }
    {
        // Una ventana entera. Lanzamiento en t=1000 (el propio D1_CHCR dura 2 ms: VIF1+VU1 hasta la primera parada);
        // 1 ms de logica; un acceso libre (T3) y uno a la cola (D2_CHCR de func_29B4F8 en t=4000, 0,5 ms dentro);
        // un manejador de 3 ms (t=6000-9000) con 2 ms de STC dentro; 1 ms despues, lectura de VIF1_STAT (sincroniza)
        // en t=10000; cierre en t=15000 con 10 ms de VU1.
        f1solape::Sonda s;
        s.abrir(1000, 0);
        s.acceso(0x10009000u, true, 0x145u, 1000);
        s.accesoFin(3000);
        s.acceso(0x10001800u, false, 0, 3500);
        s.accesoFin(3500);
        s.llamada29B4F8(4000);
        s.acceso(0x1000A000u, true, 0x105u, 4000);
        s.accesoFin(4500);
        s.manejador(true, 6000);
        s.acceso(0x10003C00u, false, 0, 6100); // en el manejador: no cuenta como acceso del EE
        s.accesoFin(6100);
        s.acceso(0x10003C10u, true, 8u, 6500);
        s.accesoFin(8500);
        s.manejador(false, 9000);
        s.acceso(0x10003C00u, false, 0, 10000);
        s.accesoFin(10000);
        s.acceso(0x10003C00u, false, 0, 11000);
        s.accesoFin(11000);
        s.cierre(15000, 10000000);
        const std::string t = s.informe(kTicsPorMs);
        contiene(t, "vent=1 ", "entera");
        contiene(t, "sinCierre=0 ", "entera");
        contiene(t, "pared_ms=14.00 ", "entera");
        // EE solo: 14 - 3 (manejador) - 2 (lanzar) - 0,5 (D2) = 8,5.
        contiene(t, "ee_ms=8.50/8.50/8.50/8.50 ", "entera");
        contiene(t, "manej_ms=3.00 ", "entera");
        contiene(t, "dispFuera_ms=2.50 ", "entera");
        contiene(t, "dispManej_ms=2.00 ", "entera");
        contiene(t, "vu1_ms=10.00 ", "entera");
        contiene(t, "conSinc=100% ", "entera");
        // Primer acceso que sincroniza: t=10000 -> 9 ms de pared - 3 de manejador - 2,5 de dispositivo = 3,5.
        contiene(t, "primSinc_ms=3.50/3.50/3.50/3.50 ", "entera");
        contiene(t, "primSincPct=41/41/41 ", "entera");
        // Primer acceso a la cola: el D2 de t=4000 -> 3 - 2 = 1 ms.
        contiene(t, "primCola_ms=1.00 ", "entera");
        contiene(t, "sinc/v=2.00 cola/v=1.00 libre/v=1.00 manejSinc/v=1.00 manejCola/v=1.00 manejLibre/v=0.00 ",
                 "entera");
        contiene(t, "29B4F8/v=1.00 prim29B4F8_ms=1.00 ", "entera");
        // Solape posible: min(EE hasta el primer acceso que sincroniza = 3,5, trabajo de dispositivos 2 + 2,5 = 4,5).
        contiene(t, "solape_ms=3.50 ", "entera");
        contiene(t, "topSinc=Vif1Lee:r:0x10003c00:2.00", "entera");
        contiene(t, "clases=Vif1Lee:2.00/1.00,Vif1Fbrst:0.00/1.00,D2Escribe:1.00/0.00,Temporizador:1.00/0.00",
                 "entera");
        const std::string t2 = s.informe(kTicsPorMs);
        contiene(t2, "vent=0 ", "olvida");
    }
    {
        // Sin accesos que sincronicen: el solape llega hasta el cierre (todo el EE de la ventana, 6 ms) si el trabajo
        // da para ello (8 ms en el lanzamiento); dos ventanas de periodo 20 ms (de lanzamiento a lanzamiento).
        f1solape::Sonda s;
        for (uint64_t base : {0ull, 20000ull})
        {
            s.abrir(base, 0);
            s.acceso(0x10009000u, true, 0x145u, base);
            s.accesoFin(base + 8000);
            s.acceso(0x70000000u, false, 0, base + 9000);
            s.accesoFin(base + 9000);
            s.cierre(base + 14000, 0);
        }
        s.abrir(40000, 0);
        const std::string t = s.informe(kTicsPorMs);
        contiene(t, "vent=2 ", "sin sinc");
        contiene(t, "conSinc=0% ", "sin sinc");
        contiene(t, "ee_ms=6.00/6.00/6.00/6.00 ", "sin sinc");
        contiene(t, "solape_ms=6.00 ", "sin sinc");
        contiene(t, "periodo_ms=20.00 ", "sin sinc");
        contiene(t, "solapePct=30.0 ", "sin sinc");
        contiene(t, "libre/v=1.00 ", "sin sinc");
    }
    {
        // Dos lanzamientos sin cierre entre ellos: la primera ventana se pierde (sinCierre); un cierre sin ventana
        // abierta no cuenta; accesos fuera de la ventana no cuentan.
        f1solape::Sonda s;
        s.acceso(0x10003C00u, false, 0, 0);
        s.accesoFin(0);
        s.cierre(500, 0);
        s.abrir(1000, 0);
        s.acceso(0x10009000u, true, 0x145u, 1000);
        s.accesoFin(1000);
        s.abrir(5000, 0);
        s.acceso(0x10009000u, true, 0x145u, 5000);
        s.accesoFin(5000);
        s.cierre(7000, 0);
        s.acceso(0x10003C00u, false, 0, 8000);
        s.accesoFin(8000);
        const std::string t = s.informe(kTicsPorMs);
        contiene(t, "vent=1 ", "sin cierre");
        contiene(t, "sinCierre=1 ", "sin cierre");
        contiene(t, "pared_ms=2.00 ", "sin cierre");
        contiene(t, "sinc/v=0.00 ", "sin cierre");
    }
    {
        // Es lanzamiento solo D1_CHCR con STR escrito fuera de un manejador.
        ++g_casos;
        if (!f1solape::Sonda::esLanzamiento(0x10009000u, true, 0x145u) ||
            f1solape::Sonda::esLanzamiento(0x10009000u, true, 0x44u) ||
            f1solape::Sonda::esLanzamiento(0x10009000u, false, 0x145u) ||
            f1solape::Sonda::esLanzamiento(0x1000A000u, true, 0x105u) ||
            !f1solape::Sonda::esLanzamiento(0xB0009000u, true, 0x100u))
        {
            ++g_fallos;
            std::printf("FALLO [esLanzamiento]\n");
        }
    }
    std::printf("%s: %d comprobaciones, %d fallos\n", g_fallos ? "MAL" : "BIEN", g_casos, g_fallos);
    return g_fallos ? 1 : 0;
}
