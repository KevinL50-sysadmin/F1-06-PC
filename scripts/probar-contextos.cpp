// Pruebas de la guarda de contexto de las funciones propias (revision-usuario-24nov T1, S6/S7): el bloque puro de
// third_party/PS2Recomp/ps2xRuntime/src/lib/ps2_port_context.h (entre PS2X-CONTEXTOS-PURO-INICIO y -FIN). Recorre
// cada celda funcion x contexto de la tabla de odd/tasks/revision-usuario-24nov.md (T1) y la clasificacion de lo que
// lee el hilo del EE (valores vistos en los registros de PS2X_PAD_DEPURAR). Uso: bash scripts/probar-contextos.sh
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "contextos-puro.inc"
using ps2x::PortContext;
using ps2x::PortFeature;
static int fallos = 0, pruebas = 0;
static void comprobar(bool c, const char *nombre)
{
    ++pruebas;
    if (!c)
    {
        ++fallos;
        std::printf("FALLO: %s\n", nombre);
    }
}
// Columnas: menus, carga, garaje, carrera, resultados, pausa, repeticion, pausa-repeticion, modo-foto, ventana-pc.
static const char *const kContextos[ps2x::kPortContextCount] = {"menus", "carga", "garaje", "carrera", "resultados",
                                                                "pausa", "repeticion", "pausa-repeticion",
                                                                "modo-foto", "ventana-pc"};
struct Fila
{
    PortFeature funcion;
    const char *nombre;
    const char *permitida; // S = se puede, N = no, una letra por columna
};
static const Fila kTabla[ps2x::kPortFeatureCount] = {
    {PortFeature::PhotoModeToggle, "modo foto F8/R3", "NNNSSNSNSN"},
    {PortFeature::PhotoModePauseEntry, "MODO FOTO de la pausa", "NNNNNSNSNN"},
    {PortFeature::PhotoModeControls, "camara libre", "NNNNNNNNSN"},
    {PortFeature::HelpBarToggle, "L3 ayuda", "NNNNNNSNSN"},
    {PortFeature::ReplayScrub, "J/K/L L2/R2/SELECT", "NNNNNNSNNN"},
    {PortFeature::HudKey, "tecla del HUD", "SSSSSSSSNN"},
    {PortFeature::PhotoKey, "foto F12", "SSSSSSSSSN"},
    {PortFeature::WindowKeys, "F10/F11", "SSSSSSSSSN"},
    {PortFeature::PcControlsCapture, "CONTROLES PC asignar", "SNSNNSNSNN"},
    {PortFeature::ControlsRemap, "reasignacion (CAMARA)", "NNNSNNNNNN"},
    {PortFeature::OrbitCamera, "camara con el stick derecho", "NNNSNNNNNN"},
    {PortFeature::TcamTuning, "ajuste de la T-Cam (F1_TCAM_AJUSTE)", "NNNSNNNNNN"},
};
static ps2x::GameSample muestra(bool juego, uint32_t servidor, uint32_t repeticion, uint32_t coche, uint32_t aviso,
                                bool carga = false)
{
    ps2x::GameSample s;
    s.game = juego;
    s.server = servidor;
    s.replay = repeticion;
    s.car = coche;
    s.notice = aviso;
    s.loading = carga;
    return s;
}
int main()
{
    char nombre[160];
    // Cada celda de la tabla.
    for (const Fila &f : kTabla)
        for (int c = 0; c < ps2x::kPortContextCount; ++c)
        {
            const bool esperada = f.permitida[c] == 'S';
            std::snprintf(nombre, sizeof(nombre), "%s en %s: %s", f.nombre, kContextos[c], esperada ? "si" : "no");
            comprobar(ps2x::portFeatureAllowed(f.funcion, static_cast<PortContext>(c)) == esperada, nombre);
        }
    // Todas las funciones estan en la tabla de la prueba (una fila nueva sin prueba falla aqui).
    {
        bool vista[ps2x::kPortFeatureCount] = {};
        for (const Fila &f : kTabla)
            vista[static_cast<int>(f.funcion)] = true;
        for (int i = 0; i < ps2x::kPortFeatureCount; ++i)
        {
            std::snprintf(nombre, sizeof(nombre), "funcion %d con fila en la prueba", i);
            comprobar(vista[i], nombre);
        }
    }
    // Fuera de rango: nunca.
    comprobar(!ps2x::portFeatureAllowed(static_cast<PortFeature>(ps2x::kPortFeatureCount), PortContext::Driving),
              "funcion fuera de rango: no");
    comprobar(!ps2x::portFeatureAllowed(PortFeature::PhotoKey, static_cast<PortContext>(ps2x::kPortContextCount)),
              "contexto fuera de rango: no");
    // Nombres de los contextos (registro [contexto]).
    for (int c = 0; c < ps2x::kPortContextCount; ++c)
    {
        std::snprintf(nombre, sizeof(nombre), "nombre del contexto %d = %s", c, kContextos[c]);
        comprobar(std::strcmp(ps2x::portContextName(static_cast<PortContext>(c)), kContextos[c]) == 0, nombre);
    }
    // Clasificacion (valores de logs/medida-ctl-t2b-*, explorar-ctl-carrera-gp-a y -tt-a).
    using ps2x::classifyGame;
    comprobar(classifyGame(muestra(false, 0, 0, 0, 0)) == PortContext::FrontEnd, "sin partida: menus");
    comprobar(classifyGame(muestra(false, 0, 0, 0, 0, true)) == PortContext::Loading, "sin partida y carga: carga");
    comprobar(classifyGame(muestra(true, 0, 0, 0, 0)) == PortContext::FrontEnd, "partida servidor 0: menus");
    comprobar(classifyGame(muestra(true, 6, 0, 0, 0)) == PortContext::FrontEnd, "partida servidor 6: menus");
    comprobar(classifyGame(muestra(true, 0, 0, 0, 0, true)) == PortContext::Loading, "partida servidor 0 y carga: carga");
    comprobar(classifyGame(muestra(true, 4, 0, 4, 0x25)) == PortContext::Driving, "en pista: carrera");
    comprobar(classifyGame(muestra(true, 4, 0, 3, 0x11)) == PortContext::Driving, "parrilla con el aviso 17: carrera");
    comprobar(classifyGame(muestra(true, 4, 0, 6, 0x25)) == PortContext::Driving, "boxes: carrera");
    comprobar(classifyGame(muestra(true, 4, 0, 0xFFFFFFFFu, 0x25)) == PortContext::Driving, "entrada (coche -1): carrera");
    comprobar(classifyGame(muestra(true, 4, 0, 4, 0x16)) == PortContext::Driving, "aviso informativo 22: carrera");
    comprobar(classifyGame(muestra(true, 4, 0, 4, 0x25, true)) == PortContext::Driving, "carrera aunque haya carga");
    comprobar(classifyGame(muestra(true, 4, 0, 7, 0x12)) == PortContext::Garage, "coche 7: garaje");
    comprobar(classifyGame(muestra(true, 4, 0, 7, 0x13)) == PortContext::Garage, "garaje de la contrarreloj");
    comprobar(classifyGame(muestra(true, 4, 0, 1, 0x25)) == PortContext::Results, "retirado: resultados");
    const uint32_t finales[] = {1u, 12u, 14u, 15u, 21u};
    for (uint32_t a : finales)
    {
        std::snprintf(nombre, sizeof(nombre), "aviso %u: resultados", a);
        comprobar(classifyGame(muestra(true, 4, 0, 4, a)) == PortContext::Results, nombre);
    }
    comprobar(classifyGame(muestra(true, 3, 0, 4, 0x25)) == PortContext::RacePaused, "servidor 3: pausa");
    comprobar(classifyGame(muestra(true, 3, 0, 7, 0x12)) == PortContext::RacePaused, "pausa en el garaje: pausa");
    comprobar(classifyGame(muestra(true, 3, 0, 4, 0x25, true)) == PortContext::RacePaused, "pausa aunque haya carga");
    comprobar(classifyGame(muestra(true, 4, 1, 4, 0x25)) == PortContext::Replay, "repeticion");
    comprobar(classifyGame(muestra(true, 4, 1, 0, 0)) == PortContext::Replay, "repeticion con el coche 0");
    comprobar(classifyGame(muestra(true, 4, 1, 1, 1)) == PortContext::Replay, "repeticion tras los resultados");
    comprobar(classifyGame(muestra(true, 3, 1, 0, 0)) == PortContext::ReplayPaused, "servidor 3 y repeticion: pausa");
    comprobar(classifyGame(muestra(false, 3, 0, 4, 0)) == PortContext::FrontEnd, "sin partida no hay pausa");
    // Al dia: carga si el juego no lo dice en kGameContextStale s (o nunca).
    using ps2x::freshGameContext;
    comprobar(freshGameContext(PortContext::RacePaused, -1.0, 10.0) == PortContext::Loading, "nunca dicho: carga");
    comprobar(freshGameContext(PortContext::RacePaused, 10.0, 10.0) == PortContext::RacePaused, "recien dicho");
    comprobar(freshGameContext(PortContext::Driving, 10.0, 10.5) == PortContext::Driving, "0,5 s: aun vale");
    comprobar(freshGameContext(PortContext::Driving, 10.0, 10.51) == PortContext::Loading, "0,51 s: carga");
    // Prioridad: la ventana PC, luego el modo foto, luego el juego.
    using ps2x::portContext;
    comprobar(portContext(PortContext::Driving, false, false) == PortContext::Driving, "solo el juego");
    comprobar(portContext(PortContext::Driving, true, false) == PortContext::PhotoMode, "modo foto sobre la carrera");
    comprobar(portContext(PortContext::Replay, true, false) == PortContext::PhotoMode, "modo foto sobre la repeticion");
    comprobar(portContext(PortContext::RacePaused, false, true) == PortContext::PcMenu, "ventana PC sobre la pausa");
    comprobar(portContext(PortContext::Driving, true, true) == PortContext::PcMenu, "ventana PC sobre el modo foto");
    // S6 de punta a punta: lo que lee el EE con la pausa abierta no deja entrar al modo foto con F8/R3, en marcha si.
    const auto foto = [](const ps2x::GameSample &s, bool modoFoto)
    {
        return ps2x::portFeatureAllowed(PortFeature::PhotoModeToggle,
                                        portContext(classifyGame(s), modoFoto, false));
    };
    comprobar(!foto(muestra(true, 3, 0, 4, 0x25), false), "S6: R3/F8 en la pausa de la carrera no entra");
    comprobar(!foto(muestra(true, 3, 1, 0, 0), false), "S6: R3/F8 en la pausa de la repeticion no entra");
    comprobar(foto(muestra(true, 4, 0, 4, 0x25), false), "S6: R3/F8 conduciendo entra");
    comprobar(foto(muestra(true, 4, 1, 4, 0x25), false), "S6: R3/F8 en la repeticion entra");
    comprobar(foto(muestra(true, 4, 0, 4, 0x25), true), "S6: R3/F8 en el modo foto sale");
    comprobar(!foto(muestra(false, 0, 0, 0, 0), false), "S6: R3/F8 en los menus no entra");
    comprobar(!foto(muestra(true, 4, 0, 7, 0x12), false), "S6: R3/F8 en el garaje no entra");
    // revision-usuario-24nov T2/T3 (S2, S3): todo lo que se mueve sin pasos de la carrera (el temblor de la camara de
    // cabina, las manos y el casco) y la vibracion del mando se paran en el modo foto, en las dos pausas del juego y en
    // la repeticion quieta (K/SELECT, o J/L2 mantenida); en lo demas siguen. Columnas como kContextos.
    const char *const congela[2] = {"NNNNNSNSSN", "NNNNNSSSSN"}; // repeticion en marcha / quieta
    for (int quieta = 0; quieta < 2; ++quieta)
        for (int c = 0; c < ps2x::kPortContextCount; ++c)
        {
            const bool esperada = congela[quieta][c] == 'S';
            std::snprintf(nombre, sizeof(nombre), "S2/S3 movimiento parado en %s (repeticion %s): %s", kContextos[c],
                          quieta ? "quieta" : "en marcha", esperada ? "si" : "no");
            comprobar(ps2x::portMotionFrozen(static_cast<PortContext>(c), quieta != 0) == esperada, nombre);
        }
    // De punta a punta: lo que lee el EE en la pausa de la repeticion y en la repeticion parada con K.
    comprobar(ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 3, 1, 0, 0)), false, false), false),
              "S2: pausa de la repeticion (servidor 3) parada");
    comprobar(ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 4, 1, 4, 0x25)), false, false), true),
              "S2: repeticion con K parada");
    comprobar(!ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 4, 1, 4, 0x25)), false, false), false),
              "S2: repeticion en marcha sigue");
    comprobar(ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 4, 0, 4, 0x25)), true, false), false),
              "S3: modo foto conduciendo parado");
    comprobar(!ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 4, 0, 4, 0x25)), false, false), true),
              "S2: conduciendo no se para aunque quede la repeticion quieta");
    // revision-usuario-25nov T1 (S1): la vibracion del mando, aparte del movimiento: tampoco en la repeticion en
    // marcha (se ve, no se conduce); en la carrera y en lo demas (menus, carga, garaje, resultados) como antes.
    const char *const vibra = "SSSSSNNNNS"; // columnas como kContextos
    for (int c = 0; c < ps2x::kPortContextCount; ++c)
    {
        const bool esperada = vibra[c] == 'S';
        std::snprintf(nombre, sizeof(nombre), "S1 vibracion en %s: %s", kContextos[c], esperada ? "si" : "no");
        comprobar(ps2x::portRumbleAllowed(static_cast<PortContext>(c)) == esperada, nombre);
    }
    // De punta a punta: lo que lee el EE.
    comprobar(!ps2x::portRumbleAllowed(portContext(classifyGame(muestra(true, 4, 1, 4, 0x25)), false, false)),
              "S1: repeticion en marcha (o parada con K) sin vibracion");
    comprobar(!ps2x::portRumbleAllowed(portContext(classifyGame(muestra(true, 3, 1, 0, 0)), false, false)),
              "S1: pausa de la repeticion sin vibracion");
    comprobar(ps2x::portRumbleAllowed(portContext(classifyGame(muestra(true, 4, 0, 4, 0x25)), false, false)),
              "S1: conduciendo vibra");
    comprobar(!ps2x::portRumbleAllowed(portContext(classifyGame(muestra(true, 4, 0, 4, 0x25)), true, false)),
              "S1: modo foto conduciendo sin vibracion (como antes)");
    comprobar(!ps2x::portRumbleAllowed(portContext(classifyGame(muestra(true, 3, 0, 4, 0x25)), false, false)),
              "S1: pausa de la carrera sin vibracion (como antes)");
    comprobar(!ps2x::portMotionFrozen(portContext(classifyGame(muestra(true, 4, 1, 4, 0x25)), false, false), false),
              "S1: la repeticion en marcha sigue animada (la camara y el piloto no se congelan)");
    std::printf("%d pruebas, %d fallos\n", pruebas, fallos);
    return fallos == 0 ? 0 : 1;
}
