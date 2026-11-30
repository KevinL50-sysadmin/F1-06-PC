// Sonda P0 (odd/tasks/rendimiento-multinucleo.md T2; solo diagnostico, F1_SONDA_P0=1 en f1_overrides.cpp): cuenta por
// fotograma, en el hilo del EE, el tiempo de CPU entre la vuelta de func_2D53C8 (lanza la lista de dibujo) y la
// siguiente entrada a func_2D52F8 (espera al fin del VIF1), que parte es VU1 o funciones del juego que tocan los
// registros del DMA (el trabajo que un hilo propio del VIF1+VU1 podria solapar), las paradas 0x9000 del VIF1 y desde
// que ra se espera. Sin dependencias del runtime para poder probarla sola (scripts/prueba_sonda_p0.cpp).
#ifndef F1_SONDA_P0_H
#define F1_SONDA_P0_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace f1sonda
{
    // Contadores leidos en cada suceso: ciclos del hilo (QueryThreadCycleTime), TSC (reloj), ns de VU1 acumulados
    // (g_ps2Vu1HostNs) y, de ellos, ciclos y ns de VU1 dentro de las funciones de dispositivo (la mas externa).
    struct Marca
    {
        uint64_t ciclos = 0;
        uint64_t tsc = 0;
        uint64_t vu1Ns = 0;
        uint64_t dispCiclos = 0;
        uint64_t dispVu1Ns = 0;
    };

    struct Unidades
    {
        double ciclosPorMs = 1.0; // ciclos del hilo por ms de CPU
        double tscPorMs = 1.0;    // tics del TSC por ms de reloj
    };

    class Sonda
    {
    public:
        static constexpr int kFunciones = 16;

        // Entrada a func_2D53C8: cierra el fotograma anterior (de lanzamiento a lanzamiento).
        void lanzarEntra(const Marca &m)
        {
            if (m_hayFotograma)
            {
                Fotograma &f = m_actual;
                f.total = resta(m, m_inicio);
                if (m_ventanaAbierta)
                    ++m_sinEspera;
                m_fotogramas.push_back(f);
            }
            m_actual = Fotograma{};
            m_inicio = m;
            m_hayFotograma = true;
            m_ventanaAbierta = false;
            m_enLanzar = true;
            m_lanzarDesde = m;
        }

        // Vuelta de func_2D53C8: abre la ventana.
        void lanzarSale(const Marca &m)
        {
            if (!m_enLanzar)
                return;
            m_enLanzar = false;
            m_actual.lanzar = resta(m, m_lanzarDesde);
            m_ventanaAbierta = true;
            m_ventanaDesde = m;
        }

        // Entrada a func_2D52F8: la primera tras lanzar cierra la ventana (con su ra).
        void esperaEntra(const Marca &m, uint32_t ra)
        {
            if (m_profEspera++ != 0)
                return;
            m_esperaDesde = m;
            if (!m_hayFotograma)
                return;
            ++m_actual.esperas;
            if (m_ventanaAbierta)
            {
                m_ventanaAbierta = false;
                m_actual.ventana = resta(m, m_ventanaDesde);
                m_actual.ventanaCerrada = true;
                m_cierre = m;
                m_actual.ra = ra;
            }
        }

        void esperaSale(const Marca &m)
        {
            if (m_profEspera == 0)
                return;
            if (--m_profEspera != 0)
                return;
            if (m_hayFotograma)
                suma(m_actual.espera, resta(m, m_esperaDesde));
        }

        // Interrupcion del VIF1 con su MARK: 0x9000 = parada para subir texturas por PATH3, 0x1000 = fin del paquete.
        // El primer 0x1000 tras entrar a esperar marca cuando se cumple la espera (su vuelta no se ve si el planificador
        // deshace la pila mientras gira): de ahi salen hastaFin (entrada a la espera -> fin del paquete) y tras (fin del
        // paquete -> siguiente lanzamiento).
        void irq(uint32_t marca, const Marca &m)
        {
            const uint32_t v = marca & 0xFFFFu;
            if (v == 0x9000u)
                ++m_actual.paradas9000;
            else if (v == 0x1000u)
            {
                ++m_actual.fin1000;
                if (m_ventanaAbierta)
                    ++m_actual.finEnVentana;
                else if (m_actual.ventanaCerrada && !m_actual.finVisto)
                {
                    m_actual.finVisto = true;
                    m_actual.hastaFin = resta(m, m_cierre);
                }
            }
            else
                ++m_actual.otras;
        }

        void finGif() { ++m_actual.finesGif; }

        // Llamada a una funcion del juego que toca registros del DMA/VIF1/GIF (indice en la tabla del llamador).
        void dispositivo(int funcion)
        {
            if (funcion < 0 || funcion >= kFunciones)
                return;
            if (m_ventanaAbierta)
                ++m_actual.dispVentana[funcion];
            else
                ++m_actual.dispFuera[funcion];
        }

        size_t fotogramas() const { return m_fotogramas.size(); }

        // Olvida el fotograma a medias (la sonda dejo de medir un rato); los cerrados se quedan para el informe.
        void descartar()
        {
            m_actual = Fotograma{};
            m_hayFotograma = m_ventanaAbierta = m_enLanzar = false;
            m_profEspera = 0;
        }

        // Resumen de los fotogramas cerrados desde el ultimo informe (y los olvida). Cifras: media/mediana/p10/p90 en
        // las principales, media en el resto.
        std::string informe(const Unidades &u, const char *const nombres[kFunciones])
        {
            const std::vector<Fotograma> fs = std::move(m_fotogramas);
            m_fotogramas.clear();
            const uint32_t sinEspera = m_sinEspera;
            m_sinEspera = 0;
            const double cpm = u.ciclosPorMs > 0.0 ? u.ciclosPorMs : 1.0;
            const double tpm = u.tscPorMs > 0.0 ? u.tscPorMs : 1.0;
            auto cpu = [cpm](const Tramo &t) { return static_cast<double>(t.ciclos) / cpm; };
            auto reloj = [tpm](const Tramo &t) { return static_cast<double>(t.tsc) / tpm; };
            auto vu1 = [](const Tramo &t) { return static_cast<double>(t.vu1Ns) * 1e-6; };
            auto disp = [cpm](const Tramo &t) { return static_cast<double>(t.dispCiclos) / cpm; };
            // VU1 fuera de las funciones de dispositivo (la que va dentro ya esta en sus ciclos).
            auto vu1Fuera = [](const Tramo &t)
            { return t.vu1Ns > t.dispVu1Ns ? static_cast<double>(t.vu1Ns - t.dispVu1Ns) * 1e-6 : 0.0; };
            auto dispVu1 = [&](const Tramo &t) { return disp(t) + vu1Fuera(t); };
            auto soloEe = [&](const Tramo &t) { return std::max(0.0, cpu(t) - dispVu1(t)); };

            std::vector<double> ventana, ventanaEe, ventanaVu1, ventanaDisp, ventanaReloj;
            std::vector<double> lanzar, lanzarVu1, espera, esperaReloj, esperaVu1;
            std::vector<double> fot, fotReloj, fotVu1, fotDispVu1, fotEe;
            std::vector<double> hastaFin, hastaFinVu1, hastaFinDisp, hastaFinReloj, tras, trasVu1, trasEe;
            double finEnVentana = 0;
            double p9000 = 0, f1000 = 0, otras = 0, finesGif = 0, dVentana = 0, dFuera = 0, esperas = 0;
            double porFuncionVentana[kFunciones] = {}, porFuncionFuera[kFunciones] = {};
            std::map<uint32_t, uint32_t> ras;
            for (const Fotograma &f : fs)
            {
                if (f.ventanaCerrada)
                {
                    ventana.push_back(cpu(f.ventana));
                    ventanaEe.push_back(soloEe(f.ventana));
                    ventanaVu1.push_back(vu1(f.ventana));
                    ventanaDisp.push_back(disp(f.ventana));
                    ventanaReloj.push_back(reloj(f.ventana));
                    ++ras[f.ra];
                }
                if (f.finVisto)
                {
                    hastaFin.push_back(cpu(f.hastaFin));
                    hastaFinVu1.push_back(vu1(f.hastaFin));
                    hastaFinDisp.push_back(disp(f.hastaFin));
                    hastaFinReloj.push_back(reloj(f.hastaFin));
                    // Lo que queda del fotograma tras el fin del paquete: total - lanzar - ventana - hastaFin.
                    Tramo r = f.total;
                    quita(r, f.lanzar);
                    quita(r, f.ventana);
                    quita(r, f.hastaFin);
                    tras.push_back(cpu(r));
                    trasVu1.push_back(vu1(r));
                    trasEe.push_back(soloEe(r));
                }
                finEnVentana += f.finEnVentana;
                lanzar.push_back(cpu(f.lanzar));
                lanzarVu1.push_back(vu1(f.lanzar));
                espera.push_back(cpu(f.espera));
                esperaReloj.push_back(reloj(f.espera));
                esperaVu1.push_back(vu1(f.espera));
                fot.push_back(cpu(f.total));
                fotReloj.push_back(reloj(f.total));
                fotVu1.push_back(vu1(f.total));
                fotDispVu1.push_back(dispVu1(f.total));
                fotEe.push_back(soloEe(f.total));
                p9000 += f.paradas9000;
                f1000 += f.fin1000;
                otras += f.otras;
                finesGif += f.finesGif;
                esperas += f.esperas;
                for (int i = 0; i < kFunciones; ++i)
                {
                    dVentana += f.dispVentana[i];
                    dFuera += f.dispFuera[i];
                    porFuncionVentana[i] += f.dispVentana[i];
                    porFuncionFuera[i] += f.dispFuera[i];
                }
            }
            const double n = fs.empty() ? 1.0 : static_cast<double>(fs.size());
            std::string t;
            char b[256];
            std::snprintf(b, sizeof(b), "fot=%zu ventanas=%zu sinEspera=%u ", fs.size(), ventana.size(), sinEspera);
            t += b;
            t += cuatro("ventana_ms", ventana);
            t += cuatro("ventanaEE_ms", ventanaEe);
            t += media("ventanaVu1_ms", ventanaVu1);
            t += media("ventanaDisp_ms", ventanaDisp);
            t += media("ventanaReloj_ms", ventanaReloj);
            t += media("lanzar_ms", lanzar);
            t += media("lanzarVu1_ms", lanzarVu1);
            t += media("espera_ms", espera);
            t += media("esperaReloj_ms", esperaReloj);
            t += media("esperaVu1_ms", esperaVu1);
            t += media("fot_ms", fot);
            t += media("fotReloj_ms", fotReloj);
            t += cuatro("fotVu1_ms", fotVu1);
            t += cuatro("fotDispVu1_ms", fotDispVu1);
            t += cuatro("fotEE_ms", fotEe);
            std::snprintf(b, sizeof(b), "conFin=%zu finEnVentana=%.0f ", hastaFin.size(), finEnVentana);
            t += b;
            t += cuatro("hastaFin_ms", hastaFin);
            t += media("hastaFinVu1_ms", hastaFinVu1);
            t += media("hastaFinDisp_ms", hastaFinDisp);
            t += media("hastaFinReloj_ms", hastaFinReloj);
            t += cuatro("tras_ms", tras);
            t += media("trasVu1_ms", trasVu1);
            t += media("trasEE_ms", trasEe);
            std::snprintf(b, sizeof(b),
                          "9000/paq=%.2f 1000/fot=%.2f otras/fot=%.2f finGif/fot=%.2f esperas/fot=%.2f dispVentana/fot=%.2f "
                          "dispFuera/fot=%.2f ",
                          f1000 > 0.0 ? p9000 / f1000 : 0.0, f1000 / n, otras / n, finesGif / n, esperas / n, dVentana / n,
                          dFuera / n);
            t += b;
            t += "ra=";
            std::vector<std::pair<uint32_t, uint32_t>> orden(ras.begin(), ras.end());
            std::sort(orden.begin(), orden.end(), [](const auto &a, const auto &c) { return a.second > c.second; });
            for (size_t i = 0; i < orden.size() && i < 4u; ++i)
            {
                std::snprintf(b, sizeof(b), "%s0x%x:%.0f%%", i ? "," : "", orden[i].first,
                              100.0 * orden[i].second / static_cast<double>(ventana.size()));
                t += b;
            }
            t += " funcs=";
            bool primera = true;
            for (int i = 0; i < kFunciones; ++i)
            {
                if (nombres[i] == nullptr || (porFuncionVentana[i] == 0.0 && porFuncionFuera[i] == 0.0))
                    continue;
                std::snprintf(b, sizeof(b), "%s%s:%.2f/%.2f", primera ? "" : ",", nombres[i], porFuncionVentana[i] / n,
                              porFuncionFuera[i] / n);
                t += b;
                primera = false;
            }
            return t;
        }

    private:
        struct Tramo
        {
            uint64_t ciclos = 0, tsc = 0, vu1Ns = 0, dispCiclos = 0, dispVu1Ns = 0;
        };
        struct Fotograma
        {
            Tramo lanzar, ventana, espera, total, hastaFin;
            bool ventanaCerrada = false, finVisto = false;
            uint32_t finEnVentana = 0;
            uint32_t ra = 0, esperas = 0;
            uint32_t paradas9000 = 0, fin1000 = 0, otras = 0, finesGif = 0;
            uint32_t dispVentana[kFunciones] = {}, dispFuera[kFunciones] = {};
        };

        static Tramo resta(const Marca &a, const Marca &b)
        {
            Tramo t;
            t.ciclos = a.ciclos - b.ciclos;
            t.tsc = a.tsc - b.tsc;
            t.vu1Ns = a.vu1Ns - b.vu1Ns;
            t.dispCiclos = a.dispCiclos - b.dispCiclos;
            t.dispVu1Ns = a.dispVu1Ns - b.dispVu1Ns;
            return t;
        }
        // a - b sin pasar de 0 (los tramos son de contadores que solo crecen).
        static void quita(Tramo &a, const Tramo &b)
        {
            a.ciclos = a.ciclos > b.ciclos ? a.ciclos - b.ciclos : 0;
            a.tsc = a.tsc > b.tsc ? a.tsc - b.tsc : 0;
            a.vu1Ns = a.vu1Ns > b.vu1Ns ? a.vu1Ns - b.vu1Ns : 0;
            a.dispCiclos = a.dispCiclos > b.dispCiclos ? a.dispCiclos - b.dispCiclos : 0;
            a.dispVu1Ns = a.dispVu1Ns > b.dispVu1Ns ? a.dispVu1Ns - b.dispVu1Ns : 0;
        }
        static void suma(Tramo &a, const Tramo &b)
        {
            a.ciclos += b.ciclos;
            a.tsc += b.tsc;
            a.vu1Ns += b.vu1Ns;
            a.dispCiclos += b.dispCiclos;
            a.dispVu1Ns += b.dispVu1Ns;
        }
        static double mediaDe(const std::vector<double> &v)
        {
            double s = 0.0;
            for (double x : v)
                s += x;
            return v.empty() ? 0.0 : s / static_cast<double>(v.size());
        }
        // Percentil por indice redondeado hacia abajo sobre la lista ordenada (p50 de 10 = el sexto).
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

        std::vector<Fotograma> m_fotogramas;
        Fotograma m_actual;
        Marca m_inicio, m_lanzarDesde, m_ventanaDesde, m_esperaDesde, m_cierre;
        bool m_hayFotograma = false, m_ventanaAbierta = false, m_enLanzar = false;
        int m_profEspera = 0;
        uint32_t m_sinEspera = 0;
    };
}

#endif // F1_SONDA_P0_H
