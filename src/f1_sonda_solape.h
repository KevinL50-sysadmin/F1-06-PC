// Sonda del solape (odd/tasks/rendimiento-multinucleo.md T6, paso 1; solo diagnostico, F1_SONDA_SOLAPE=1 en
// f1_overrides.cpp): por fotograma, los accesos del EE a dispositivos FUERA de los manejadores de interrupcion entre el
// lanzamiento del DMA del VIF1 (escritura de D1_CHCR con STR, func_2D55E8 0x2d5680) y la siguiente entrada a
// func_2D5390 desde 0x143c70 (la espera real por esa lista, L12), con su tiempo de EE desde el lanzamiento, y si con el
// diseno A (VIF1/VU1/GIF en un trabajador asincrono) harian esperar al EE a que el trabajador acabe (GS, registros de
// D1/D2/VIF1 que se leen, memoria de la VU1, CSR del GS, presentacion), irian a la cola FIFO del trabajador (escrituras
// de D1/D2 y la reanudacion STC del VIF1) o no le tocan (scratchpad y canales 8/9, D_STAT, temporizadores, INTC, VU0).
// El "tiempo de EE" es el de pared menos el de los manejadores y el de dentro de los accesos (el VIF1+VU1 que hoy corre
// dentro de la escritura de D1_CHCR o de VIF1_FBRST): lo que el EE podria adelantar con el trabajador ocupado.
// Sin dependencias del runtime para poder probarla sola (scripts/prueba_sonda_solape.cpp).
#ifndef F1_SONDA_SOLAPE_H
#define F1_SONDA_SOLAPE_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace f1solape
{
    enum class Grupo : uint8_t
    {
        Libre = 0,      // el trabajador no lo toca
        Cola = 1,       // va a la cola FIFO del trabajador, sin esperar
        Sincroniza = 2, // el EE esperaria a que el trabajador acabe
    };

    enum class Clase : uint8_t
    {
        GsPantalla, // PMODE..BGCOLOR (0x12000000-0x120000F0): la presentacion
        GsCsr,      // CSR (FINISH, SIGNAL, ...)
        GsOtro,     // IMR, BUSDIR, SIGLBLID
        Gif,        // registros del GIF y GIF_FIFO
        Vif1Lee,    // lectura de un registro del VIF1
        Vif1Fbrst,  // VIF1_FBRST con STC (reanudar tras una parada)
        Vif1Otro,   // otra escritura a un registro del VIF1
        Vif1Fifo,   // VIF1_FIFO
        D1Lee,
        D1Escribe,
        D2Lee,
        D2Escribe,
        Vu1Mem,
        Dstat,
        Spr,          // scratchpad y canales 8/9 (desde/hacia el scratchpad)
        Temporizador, // T0-T3
        Intc,
        Vu0,      // memoria de la VU0, VIF0 y su canal 0
        DmacOtro, // D_CTRL, D_PCR, D_SQWC, D_RBSR, D_RBOR, D_STADR, D_ENABLER/W
        Otro,     // SIF, IPU, demas canales, BIOS
        SyscallGs, // SetGsCrt, GsGetIMR, GsPutIMR
        Syscall,
        Cuenta
    };

    struct Tipo
    {
        Clase clase = Clase::Otro;
        Grupo grupo = Grupo::Libre;
    };

    inline const char *nombre(Clase c)
    {
        static const char *const k[] = {"GsPantalla", "GsCsr", "GsOtro", "Gif", "Vif1Lee", "Vif1Fbrst", "Vif1Otro",
                                        "Vif1Fifo", "D1Lee", "D1Escribe", "D2Lee", "D2Escribe", "Vu1Mem", "Dstat",
                                        "Spr", "Temporizador", "Intc", "Vu0", "DmacOtro", "Otro", "SyscallGs",
                                        "Syscall"};
        const unsigned i = static_cast<unsigned>(c);
        return i < static_cast<unsigned>(Clase::Cuenta) ? k[i] : "?";
    }

    inline Grupo grupoDe(Clase c)
    {
        switch (c)
        {
        case Clase::GsPantalla:
        case Clase::GsCsr:
        case Clase::GsOtro:
        case Clase::Gif:
        case Clase::Vif1Lee:
        case Clase::Vif1Otro:
        case Clase::Vif1Fifo:
        case Clase::D1Lee:
        case Clase::D2Lee:
        case Clase::Vu1Mem:
        case Clase::SyscallGs:
            return Grupo::Sincroniza;
        case Clase::Vif1Fbrst:
        case Clase::D1Escribe:
        case Clase::D2Escribe:
            return Grupo::Cola;
        default:
            return Grupo::Libre;
        }
    }

    // Direccion fisica como la ve el runtime (KSEG0/1 -> fisica; el scratchpad 0x70000000 se queda).
    inline uint32_t fisica(uint32_t dir)
    {
        return dir >= 0x80000000u ? (dir & 0x1FFFFFFFu) : dir;
    }

    inline Clase claseDe(uint32_t dir, bool escritura, uint32_t valor)
    {
        if (dir >= 0x70000000u && dir < 0x70004000u)
            return Clase::Spr;
        const uint32_t f = fisica(dir);
        if (f >= 0x12000000u && f < 0x12002000u)
        {
            const uint32_t r = (f - 0x12000000u) & ~0x7u;
            if (r < 0x1000u)
                return Clase::GsPantalla;
            return r == 0x1000u ? Clase::GsCsr : Clase::GsOtro;
        }
        if (f < 0x10002000u)
            return f < 0x10000000u ? Clase::Otro : Clase::Temporizador;
        if (f >= 0x11000000u && f < 0x11008000u)
            return Clase::Vu0;
        if (f >= 0x11008000u && f < 0x11010000u)
            return Clase::Vu1Mem;
        if ((f >= 0x10003000u && f < 0x10003800u) || (f >= 0x10006000u && f < 0x10007000u))
            return Clase::Gif;
        if ((f >= 0x10003800u && f < 0x10003C00u) || (f >= 0x10004000u && f < 0x10005000u) ||
            (f >= 0x10008000u && f < 0x10009000u))
            return Clase::Vu0;
        if (f >= 0x10003C00u && f < 0x10004000u)
        {
            if (!escritura)
                return Clase::Vif1Lee;
            return ((f & ~0xFu) == 0x10003C10u && (valor & 0x8u) != 0u && (valor & 0x1u) == 0u) ? Clase::Vif1Fbrst
                                                                                               : Clase::Vif1Otro;
        }
        if (f >= 0x10005000u && f < 0x10006000u)
            return Clase::Vif1Fifo;
        if (f >= 0x10009000u && f < 0x1000A000u)
            return escritura ? Clase::D1Escribe : Clase::D1Lee;
        if (f >= 0x1000A000u && f < 0x1000B000u)
            return escritura ? Clase::D2Escribe : Clase::D2Lee;
        if (f >= 0x1000D000u && f < 0x1000E000u)
            return Clase::Spr;
        if (f == 0x1000E010u)
            return Clase::Dstat;
        if ((f >= 0x1000E000u && f < 0x1000E100u) || f == 0x1000F520u || f == 0x1000F590u)
            return Clase::DmacOtro;
        if (f == 0x1000F000u || f == 0x1000F010u)
            return Clase::Intc;
        return Clase::Otro;
    }

    inline Tipo clasificar(uint32_t dir, bool escritura, uint32_t valor)
    {
        Tipo t;
        t.clase = claseDe(dir, escritura, valor);
        t.grupo = grupoDe(t.clase);
        return t;
    }

    // Llamadas al sistema: SetGsCrt (0x02), GsGetIMR (0x70) y GsPutIMR (0x71) tocan el GS.
    inline Tipo clasificarSyscall(uint32_t id)
    {
        Tipo t;
        t.clase = (id == 0x02u || id == 0x70u || id == 0x71u) ? Clase::SyscallGs : Clase::Syscall;
        t.grupo = grupoDe(t.clase);
        return t;
    }

    class Sonda
    {
    public:
        static constexpr int kClases = static_cast<int>(Clase::Cuenta);

        // Escritura de D1_CHCR con STR (el lanzamiento de la lista).
        static bool esLanzamiento(uint32_t dir, bool escritura, uint32_t valor)
        {
            return escritura && fisica(dir) == 0x10009000u && (valor & 0x100u) != 0u;
        }

        bool enManejador() const { return m_profManejador > 0; }
        bool abierta() const { return m_abierta; }

        // Lanzamiento fuera de un manejador: abre una ventana (y pierde la anterior si no se cerro). El acceso que
        // lanza (el siguiente acceso()) cuenta como trabajo de dispositivo, no como acceso del EE.
        void abrir(uint64_t tsc, uint64_t vu1Ns)
        {
            if (m_abierta)
                ++m_sinCierre;
            if (m_ultimaAbierta && m_hayUltimo)
                m_ventanas.back().periodo = tsc - m_ultimoInicio;
            m_v = Ventana{};
            m_v.inicio = tsc;
            m_v.vu1Inicio = vu1Ns;
            m_abierta = true;
            m_lanzando = true;
            m_ultimoInicio = tsc;
            m_hayUltimo = true;
            m_ultimaAbierta = false;
        }

        // Antes de un acceso del EE a una direccion especial (ya filtrada por el runtime).
        void acceso(uint32_t dir, bool escritura, uint32_t valor, uint64_t tsc)
        {
            if (m_profAcceso++ != 0)
                return;
            m_accesoDesde = tsc;
            m_accesoEnVentana = m_abierta;
            m_accesoEnManejador = enManejador();
            if (!m_abierta)
                return;
            if (m_lanzando)
            {
                m_lanzando = false;
                return;
            }
            anotar(clasificar(dir, escritura, valor), dir, escritura, tsc);
        }

        void accesoFin(uint64_t tsc)
        {
            if (m_profAcceso == 0 || --m_profAcceso != 0)
                return;
            if (!m_accesoEnVentana || !m_abierta)
                return;
            const uint64_t d = tsc - m_accesoDesde;
            if (m_accesoEnManejador)
                m_v.dispManej += d;
            else
                m_v.dispFuera += d;
        }

        void syscall(uint32_t id, uint64_t tsc)
        {
            if (m_profAcceso++ != 0)
                return;
            m_accesoDesde = tsc;
            m_accesoEnVentana = m_abierta;
            m_accesoEnManejador = enManejador();
            if (m_abierta)
                anotar(clasificarSyscall(id), id, false, tsc);
        }

        void syscallFin(uint64_t tsc) { accesoFin(tsc); }

        void manejador(bool entra, uint64_t tsc)
        {
            if (entra)
            {
                if (m_profManejador++ == 0)
                    m_manejadorDesde = tsc;
                return;
            }
            if (m_profManejador == 0 || --m_profManejador != 0)
                return;
            if (m_abierta && tsc >= m_v.inicio)
                m_v.manej += tsc - std::max(m_manejadorDesde, m_v.inicio);
        }

        // Llamada a func_29B4F8 (lanza el D2 desde la logica).
        void llamada29B4F8(uint64_t tsc)
        {
            if (!m_abierta || enManejador())
                return;
            if (m_v.n29B4F8++ == 0)
                m_v.prim29B4F8 = eeDesde(tsc);
        }

        // Entrada a func_2D5390 desde 0x143c70: cierra la ventana.
        void cierre(uint64_t tsc, uint64_t vu1Ns)
        {
            if (!m_abierta || enManejador())
                return;
            m_v.pared = tsc - m_v.inicio;
            m_v.vu1 = vu1Ns - m_v.vu1Inicio;
            m_v.ee = eeDesde(tsc);
            m_ventanas.push_back(m_v);
            m_abierta = false;
            m_ultimaAbierta = true;
        }

        // Resumen de las ventanas cerradas desde el ultimo informe (y las olvida).
        std::string informe(double ticsPorMs)
        {
            const double tpm = ticsPorMs > 0.0 ? ticsPorMs : 1.0;
            auto ms = [tpm](uint64_t t) { return static_cast<double>(t) / tpm; };
            const std::vector<Ventana> vs = std::move(m_ventanas);
            m_ventanas.clear();
            m_ultimaAbierta = false;
            const uint32_t sinCierre = m_sinCierre;
            m_sinCierre = 0;
            std::map<std::pair<uint32_t, int>, uint32_t> top;
            for (auto &p : m_top)
                top[p.first] += p.second;
            m_top.clear();

            std::vector<double> pared, ee, manej, dispFuera, dispManej, vu1, primSinc, primSincPct, primCola, prim29,
                solape;
            double sumSolapePer = 0, sumPer = 0, periodos = 0, sumPeriodo = 0, conSinc = 0, n29 = 0;
            double n[3] = {}, nManej[3] = {};
            double porClase[kClases] = {}, porClaseManej[kClases] = {};
            for (const Ventana &v : vs)
            {
                pared.push_back(ms(v.pared));
                ee.push_back(ms(v.ee));
                manej.push_back(ms(v.manej));
                dispFuera.push_back(ms(v.dispFuera));
                dispManej.push_back(ms(v.dispManej));
                vu1.push_back(static_cast<double>(v.vu1) * 1e-6);
                const uint64_t hasta = v.haySinc ? v.primSinc : v.ee;
                const double s = std::min(ms(hasta), ms(v.dispFuera + v.dispManej));
                solape.push_back(s);
                if (v.haySinc)
                {
                    ++conSinc;
                    primSinc.push_back(ms(v.primSinc));
                    primSincPct.push_back(v.ee ? 100.0 * static_cast<double>(v.primSinc) / static_cast<double>(v.ee)
                                               : 0.0);
                }
                if (v.hayCola)
                    primCola.push_back(ms(v.primCola));
                n29 += v.n29B4F8;
                if (v.n29B4F8)
                    prim29.push_back(ms(v.prim29B4F8));
                if (v.periodo)
                {
                    ++periodos;
                    sumPeriodo += ms(v.periodo);
                    sumSolapePer += s;
                    sumPer += ms(v.periodo);
                }
                for (int g = 0; g < 3; ++g)
                {
                    n[g] += v.n[g];
                    nManej[g] += v.nManej[g];
                }
                for (int c = 0; c < kClases; ++c)
                {
                    porClase[c] += v.porClase[c];
                    porClaseManej[c] += v.porClaseManej[c];
                }
            }
            const double nv = vs.empty() ? 1.0 : static_cast<double>(vs.size());
            std::string t;
            char b[512];
            std::snprintf(b, sizeof(b), "vent=%zu sinCierre=%u ", vs.size(), sinCierre);
            t += b;
            t += media("pared_ms", pared);
            t += cuatro("ee_ms", ee);
            t += media("manej_ms", manej);
            t += media("dispFuera_ms", dispFuera);
            t += media("dispManej_ms", dispManej);
            t += media("vu1_ms", vu1);
            std::snprintf(b, sizeof(b), "conSinc=%.0f%% ", 100.0 * conSinc / nv);
            t += b;
            t += cuatro("primSinc_ms", primSinc);
            std::snprintf(b, sizeof(b), "primSincPct=%.0f/%.0f/%.0f ", percentil(primSincPct, 0.5),
                          percentil(primSincPct, 0.1), percentil(primSincPct, 0.9));
            t += b;
            t += media("primCola_ms", primCola);
            std::snprintf(b, sizeof(b),
                          "sinc/v=%.2f cola/v=%.2f libre/v=%.2f manejSinc/v=%.2f manejCola/v=%.2f manejLibre/v=%.2f ",
                          n[2] / nv, n[1] / nv, n[0] / nv, nManej[2] / nv, nManej[1] / nv, nManej[0] / nv);
            t += b;
            std::snprintf(b, sizeof(b), "29B4F8/v=%.2f ", n29 / nv);
            t += b;
            t += media("prim29B4F8_ms", prim29);
            t += media("solape_ms", solape);
            std::snprintf(b, sizeof(b), "periodo_ms=%.2f solapePct=%.1f ", periodos ? sumPeriodo / periodos : 0.0,
                          sumPer > 0.0 ? 100.0 * sumSolapePer / sumPer : 0.0);
            t += b;
            // Las 6 direcciones que mas sincronizan (fuera de manejadores), por ventana.
            std::vector<std::pair<std::pair<uint32_t, int>, uint32_t>> orden(top.begin(), top.end());
            std::sort(orden.begin(), orden.end(), [](const auto &a, const auto &c) { return a.second > c.second; });
            t += "topSinc=";
            for (size_t i = 0; i < orden.size() && i < 6u; ++i)
            {
                const uint32_t dir = orden[i].first.first;
                const int clave = orden[i].first.second;
                const Clase c = static_cast<Clase>(clave >> 1);
                std::snprintf(b, sizeof(b), "%s%s:%s:0x%x:%.2f", i ? "," : "", nombre(c), (clave & 1) ? "w" : "r",
                              dir, orden[i].second / nv);
                t += b;
            }
            t += " clases=";
            bool primera = true;
            for (int c = 0; c < kClases; ++c)
            {
                if (porClase[c] == 0.0 && porClaseManej[c] == 0.0)
                    continue;
                std::snprintf(b, sizeof(b), "%s%s:%.2f/%.2f", primera ? "" : ",", nombre(static_cast<Clase>(c)),
                              porClase[c] / nv, porClaseManej[c] / nv);
                t += b;
                primera = false;
            }
            return t;
        }

    private:
        struct Ventana
        {
            uint64_t inicio = 0, vu1Inicio = 0;
            uint64_t pared = 0, ee = 0, manej = 0, dispFuera = 0, dispManej = 0, vu1 = 0, periodo = 0;
            bool haySinc = false, hayCola = false;
            uint64_t primSinc = 0, primCola = 0, prim29B4F8 = 0;
            uint32_t n29B4F8 = 0;
            uint32_t n[3] = {}, nManej[3] = {};
            uint32_t porClase[kClases] = {}, porClaseManej[kClases] = {};
        };

        // Tiempo de EE desde el lanzamiento: pared - manejadores - accesos (fuera de manejadores).
        uint64_t eeDesde(uint64_t tsc) const
        {
            const uint64_t pared = tsc - m_v.inicio;
            const uint64_t fuera = m_v.manej + m_v.dispFuera;
            return pared > fuera ? pared - fuera : 0u;
        }

        void anotar(const Tipo &tipo, uint32_t dir, bool escritura, uint64_t tsc)
        {
            const int g = static_cast<int>(tipo.grupo), c = static_cast<int>(tipo.clase);
            if (enManejador())
            {
                ++m_v.nManej[g];
                ++m_v.porClaseManej[c];
                return;
            }
            ++m_v.n[g];
            ++m_v.porClase[c];
            if (tipo.grupo == Grupo::Sincroniza)
            {
                if (!m_v.haySinc)
                {
                    m_v.haySinc = true;
                    m_v.primSinc = eeDesde(tsc);
                }
                ++m_top[{tipo.clase == Clase::SyscallGs || tipo.clase == Clase::Syscall ? dir : (fisica(dir) & ~3u),
                         (c << 1) | (escritura ? 1 : 0)}];
            }
            else if (tipo.grupo == Grupo::Cola && !m_v.hayCola)
            {
                m_v.hayCola = true;
                m_v.primCola = eeDesde(tsc);
            }
        }

        static double mediaDe(const std::vector<double> &v)
        {
            double s = 0.0;
            for (double x : v)
                s += x;
            return v.empty() ? 0.0 : s / static_cast<double>(v.size());
        }
        // Percentil por indice redondeado hacia abajo sobre la lista ordenada.
        static double percentil(std::vector<double> v, double p)
        {
            if (v.empty())
                return 0.0;
            std::sort(v.begin(), v.end());
            size_t i = static_cast<size_t>(p * static_cast<double>(v.size()));
            return v[std::min(i, v.size() - 1u)];
        }
        static std::string media(const char *nombre, const std::vector<double> &v)
        {
            char b[96];
            std::snprintf(b, sizeof(b), "%s=%.2f ", nombre, mediaDe(v));
            return b;
        }
        static std::string cuatro(const char *nombre, const std::vector<double> &v)
        {
            char b[128];
            std::snprintf(b, sizeof(b), "%s=%.2f/%.2f/%.2f/%.2f ", nombre, mediaDe(v), percentil(v, 0.5),
                          percentil(v, 0.1), percentil(v, 0.9));
            return b;
        }

        std::vector<Ventana> m_ventanas;
        Ventana m_v;
        std::map<std::pair<uint32_t, int>, uint32_t> m_top;
        bool m_abierta = false, m_lanzando = false, m_hayUltimo = false, m_ultimaAbierta = false;
        bool m_accesoEnVentana = false, m_accesoEnManejador = false;
        int m_profAcceso = 0, m_profManejador = 0;
        uint64_t m_accesoDesde = 0, m_manejadorDesde = 0, m_ultimoInicio = 0;
        uint32_t m_sinCierre = 0;
    };
}

#endif // F1_SONDA_SOLAPE_H
