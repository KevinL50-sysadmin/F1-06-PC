// Pruebas del bloque puro de la camara de TV (src/f1_overrides.cpp, entre F1TCAM-PURO-INICIO y -FIN; tarea
// odd/tasks/camara-tv.md T2): el tipo 9 en la lista del triangulo (listas 0 y 4, detras del 2), la definicion de la
// T-Cam en la copia de la pila (revision-usuario-24nov T5, S1: como en las tomas de TV de 2006, detras, encima y algo
// a la izquierda del ojo del piloto, tipo 3, objetivo hacia delante con su cabeceo, FOV y plano cercano), el ajuste
// por equipo sobre esa base (T8, S9: el equipo por su ojo del piloto; los que no estan y los desconocidos, la base) y
// la herramienta de ajuste (teclas y tcam.ini). Uso: bash scripts/probar-tcam.sh
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "tcam-puro.inc"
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
static bool cerca(float a, float b, float tolerancia = 1e-4f) { return std::fabs(a - b) <= tolerancia; }
static bool iguales(const uint32_t *a, const uint32_t *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}
static bool igualesBits(const float *a, const float *b, int n) { return std::memcmp(a, b, sizeof(float) * n) == 0; }

int main()
{
    using namespace tcam;
    comprobar(kTipo == 9u && kTipoAnterior == 2u && kTipoOjo == 3u, "ranura 9, detras del 2, ojo del piloto 3 (T5)");

    // (a) Listas: solo la 0 (triangulo) y la 4.
    comprobar(listaConTcam(0u) && listaConTcam(4u), "listas 0 y 4: con T-Cam");
    comprobar(!listaConTcam(1u) && !listaConTcam(2u) && !listaConTcam(3u) && !listaConTcam(5u) && !listaConTcam(6u),
              "listas 1, 2, 3, 5 y otras: sin T-Cam");
    // revision S10/T9: en pantalla partida (2 jugadores o mas) ninguna lista lleva la T-Cam.
    // El recuento (*0x3FE5BC + 0x3C) aun vale 0 al montar las listas (T9, split-e2): manda el modo del menu principal.
    comprobar(conTcam(0u, 1u, false) && conTcam(4u, 1u, false), "un jugador: listas 0 y 4 con T-Cam");
    comprobar(conTcam(0u, 0u, false) && conTcam(4u, 0u, false), "sin recuento (0, carrera sin leer) y SinglePlayer: con T-Cam");
    comprobar(!conTcam(0u, 0u, true) && !conTcam(4u, 0u, true), "MultiPlayer con el recuento aun en 0: sin T-Cam");
    comprobar(!conTcam(0u, 2u, false) && !conTcam(4u, 2u, true), "pantalla partida (2 jugadores): sin T-Cam");
    comprobar(!conTcam(0u, 3u, false) && !conTcam(0u, 0xFFFFFFFFu, false), "mas de 2 o basura: sin T-Cam");
    comprobar(!conTcam(1u, 1u, false) && !conTcam(2u, 0u, false) && !conTcam(3u, 2u, true),
              "otras listas: sin T-Cam con cualquier recuento");
    // El modo sale de graph.outcome del menu principal; los demas sucesos no lo cambian.
    comprobar(modoDelMenu("MultiPlayer") == 1, "MultiPlayer: pantalla partida");
    comprobar(modoDelMenu("SinglePlayer") == 0, "SinglePlayer: un jugador");
    comprobar(modoDelMenu("InstantRace") == -1 && modoDelMenu("Start") == -1 && modoDelMenu("game") == -1 &&
                  modoDelMenu("") == -1 && modoDelMenu("multiplayer") == -1,
              "otros sucesos: el modo no cambia");
    {
        // Con sitio: [1, 0, 2, 3, 4] capacidad 8 -> [1, 0, 2, 9, 3, 4]; el triangulo: 2, 9, 3, 4, 1, 0.
        uint32_t t[8] = {1, 0, 2, 3, 4, 0xAA, 0xBB, 0xCC};
        uint32_t n = 5u, indice = 2u;
        comprobar(insertar(t, n, 8u, indice, 2u), "con sitio: se mete");
        const uint32_t esperado[6] = {1, 0, 2, 9, 3, 4};
        comprobar(n == 6u && iguales(t, esperado, 6u), "con sitio: [1, 0, 2, 9, 3, 4]");
        comprobar(t[6] == 0xBBu && t[7] == 0xCCu, "no escribe mas alla del nuevo final");
        comprobar(indice == 2u, "la camara elegida (tipo 2, antes de la T-Cam) sigue elegida");
        // Ya esta: no cambia nada.
        uint32_t copia[8];
        std::memcpy(copia, t, sizeof(t));
        uint32_t n2 = n, i2 = 3u;
        comprobar(!insertar(t, n2, 8u, i2, 9u), "ya esta: no se mete otra vez");
        comprobar(n2 == 6u && i2 == 3u && iguales(t, copia, 8u), "ya esta: lista, final e indice iguales");
    }
    {
        // El indice apunta a un tipo de detras del 2: sigue en el mismo tipo.
        uint32_t t[8] = {1, 0, 2, 3, 4};
        uint32_t n = 5u, indice = 3u; // tipo 3 (cockpit)
        insertar(t, n, 8u, indice, 3u);
        comprobar(t[indice] == 3u && indice == 4u, "elegida la 3: sigue la 3 (indice 3 -> 4)");
        uint32_t u[8] = {1, 0, 2, 3, 4};
        uint32_t m = 5u, j = 4u; // tipo 4 (morro)
        insertar(u, m, 8u, j, 4u);
        comprobar(u[j] == 4u && j == 5u, "elegida la 4: sigue la 4");
        uint32_t v[8] = {1, 0, 2, 3, 4};
        uint32_t k = 5u, l = 0u; // tipo 1 (persecucion lejana)
        insertar(v, k, 8u, l, 1u);
        comprobar(v[l] == 1u && l == 0u, "elegida la 1 (delante del 2): mismo indice");
    }
    {
        // Preferencia guardada = 9: func_1FB240 no la encontro (indice 0); al meterla, la elegida es la T-Cam.
        uint32_t t[8] = {1, 0, 2, 3, 4};
        uint32_t n = 5u, indice = 0u;
        insertar(t, n, 8u, indice, 9u);
        comprobar(indice == 3u && t[indice] == 9u, "preferencia 9: empieza en la T-Cam");
    }
    {
        // Sin sitio: capacidad 5 con 5 tipos: nada cambia (sin pedir memoria).
        uint32_t t[5] = {1, 0, 2, 3, 4};
        const uint32_t copia[5] = {1, 0, 2, 3, 4};
        uint32_t n = 5u, indice = 4u;
        comprobar(!insertar(t, n, 5u, indice, 9u), "sin sitio: no se mete");
        comprobar(n == 5u && indice == 4u && iguales(t, copia, 5u), "sin sitio: lista, final e indice iguales");
    }
    {
        // Sin el 2: nada cambia.
        uint32_t t[8] = {13, 12};
        const uint32_t copia[2] = {13, 12};
        uint32_t n = 2u, indice = 1u;
        comprobar(!insertar(t, n, 8u, indice, 9u) && n == 2u && indice == 1u && iguales(t, copia, 2u),
                  "lista sin el tipo 2: igual");
        uint32_t vacia[4] = {0, 0, 0, 0};
        uint32_t cero = 0u, i0 = 0u;
        comprobar(!insertar(vacia, cero, 4u, i0, 9u) && cero == 0u, "lista vacia: igual");
    }
    {
        // Indice fuera de la lista (vector raro): no se toca.
        uint32_t t[8] = {1, 0, 2, 3, 4};
        uint32_t n = 5u, indice = 7u;
        insertar(t, n, 8u, indice, 2u);
        comprobar(indice == 7u, "indice fuera de la lista: se deja");
    }

    // (b) Definicion de la T-Cam (64 bytes: ojo +0x00, objetivo +0x10, medio FOV +0x20, cerca +0x24, ... bandera +0x3C).
    const float capsula[16] = {-0.001f, 0.736f, 0.414f, 1.0f, -0.007f, 0.688f, 1.388f, 1.0f,
                               0.578f, 0.15f, 1.0f, 1.0f, -13.0f, 0.0f, 1.0f, 0.0f}; // tipo 3 (el ojo del piloto)
    float ranura[16] = {0.005f, 0.952f, 0.221f, 1.0f, -0.001f, -0.107f, 10.361f, 1.0f,
                        0.615f, 0.57f, 1.0f, 1.0f, -1.0f, 0.0f, 1.0f, 0.0f}; // tipo 9, como en la tabla
    const uint32_t banderaRigida = 0u;
    std::memcpy(&ranura[15], &banderaRigida, 4u);
    const float sinGlobal[3] = {0.0f, 0.0f, 0.0f};
    {
        const Ajuste a; // de partida
        // T5 (S1): como en la TV de 2006, la camara va detras y encima del casco (el casco asoma abajo) y algo a la
        // izquierda (el casco sale a la derecha del centro en casi todos los equipos; build/camara-tv/referencias).
        comprobar(a.z <= -0.25f && a.z >= -0.40f, "de partida: detras del ojo del piloto (25-40 cm; mas, dentro de la toma de aire)");
        comprobar(a.y >= 0.15f && a.y <= 0.45f, "de partida: encima del ojo del piloto (15-45 cm)");
        comprobar(a.x <= -0.03f && a.x >= -0.20f, "de partida: algo a la izquierda (3-20 cm), como en la TV");
        comprobar(a.cabeceo < -7.9f && a.cabeceo > -16.1f, "de partida: cabeceo hacia abajo (8-16 grados)");
        comprobar(a.fov >= 60.0f && a.fov <= 80.0f, "de partida: FOV vertical angular");
        comprobar(a.cerca > 0.0f && a.cerca <= 0.15f, "de partida: plano cercano corto (se ve el casco)");
        float d[16];
        std::memcpy(d, ranura, sizeof(d));
        comprobar(definir(kTipo, d, capsula, sinGlobal, sinGlobal, a), "tipo 9: se reescribe");
        comprobar(cerca(d[0], capsula[0] + a.x) && cerca(d[1], capsula[1] + a.y) && cerca(d[2], capsula[2] + a.z),
                  "ojo = el del piloto (tipo 3) + el desplazamiento de partida");
        const float dx = d[4] - d[0], dy = d[5] - d[1], dz = d[6] - d[2];
        const float largo = std::sqrt(dx * dx + dy * dy + dz * dz);
        comprobar(cerca(largo, 1.0f, 1e-3f), "objetivo a 1 m del ojo");
        comprobar(cerca(dx, 0.0f) && dz > 0.9f, "mira hacia delante (+z), sin guinada");
        comprobar(cerca(std::atan2(dy, dz) * 180.0f / kPi, a.cabeceo, 1e-3f), "con el cabeceo pedido");
        comprobar(cerca(d[8] * 2.0f * 180.0f / kPi, a.fov, 1e-3f), "+0x20 = medio FOV vertical en radianes");
        comprobar(d[9] == a.cerca, "+0x24 = plano cercano");
        comprobar(igualesBits(d + 10, ranura + 10, 6) && d[3] == ranura[3] && d[7] == ranura[7],
                  "lo demas (w, +0x28..+0x3C, bandera rigida) como el tipo 9");
    }
    {
        // Ajuste de prueba (herramienta): el ojo se mueve sobre el del piloto; los desplazamientos globales del juego
        // (*(0x4A3200), *(0x4A3210)) se suman como a cualquier camara.
        Ajuste a;
        a.x = 0.02f;
        a.y = 0.1f;
        a.z = -0.05f;
        a.cabeceo = -20.0f;
        a.fov = 60.0f;
        a.cerca = 0.2f;
        const float gOjo[3] = {1.0f, 2.0f, 3.0f}, gObj[3] = {0.5f, 0.5f, 0.5f};
        float d[16];
        std::memcpy(d, ranura, sizeof(d));
        definir(kTipo, d, capsula, gOjo, gObj, a);
        comprobar(cerca(d[0], -0.001f + 0.02f + 1.0f) && cerca(d[1], 0.736f + 0.1f + 2.0f) &&
                      cerca(d[2], 0.414f - 0.05f + 3.0f),
                  "ajuste y desplazamiento global sumados al ojo");
        const float dy = d[5] - (0.736f + 0.1f + 0.5f), dz = d[6] - (0.414f - 0.05f + 0.5f);
        comprobar(cerca(d[4], -0.001f + 0.02f + 0.5f) && cerca(std::atan2(dy, dz) * 180.0f / kPi, -20.0f, 1e-3f),
                  "objetivo con el desplazamiento global del objetivo y el cabeceo");
        comprobar(cerca(d[8], 30.0f * kPi / 180.0f) && d[9] == 0.2f, "FOV y plano cercano del ajuste");
    }
    {
        // Los demas tipos: no se tocan.
        const Ajuste a;
        bool ninguno = true;
        for (uint32_t tipo = 0; tipo < 14u; ++tipo)
        {
            if (tipo == kTipo)
                continue;
            float d[16];
            std::memcpy(d, ranura, sizeof(d));
            ninguno = !definir(tipo, d, capsula, sinGlobal, sinGlobal, a) && igualesBits(d, ranura, 16) && ninguno;
        }
        comprobar(ninguno, "tipos 0-8 y 10-13: la definicion sin tocar");
        float d[16];
        std::memcpy(d, ranura, sizeof(d));
        float rota[16];
        std::memcpy(rota, capsula, sizeof(rota));
        rota[1] = std::nanf("");
        comprobar(!definir(kTipo, d, rota, sinGlobal, sinGlobal, a) && igualesBits(d, ranura, 16),
                  "ojo del piloto que no es un numero: no se toca");
    }

    // (c) revision-usuario-24nov T8 (S9): ajuste por equipo sobre la base aprobada (63d231e), solo en los coches que no
    // se parecian a su toma de 2006. El equipo sale del ojo del piloto (tipo 3) de su tabla: uno distinto por coche.
    {
        comprobar(kEquipos == 11, "11 equipos");
        // Los ojos del tipo 3 de cada equipo (registros [f1-06:tcam] de logs/revision/explorar-tcam-*.out.log).
        const float ojos[11][3] = {
            {-0.000999f, 0.736095f, 0.413802f}, // Renault
            {-0.001588f, 0.717157f, 0.505051f}, // McLaren
            {-0.000539f, 0.707556f, 0.360606f}, // Ferrari
            {-0.00065f, 0.701324f, 0.359696f},  // Toyota
            {-0.000893f, 0.724651f, 0.397264f}, // Williams
            {-0.001249f, 0.737986f, 0.452488f}, // Honda
            {4e-06f, 0.751993f, 0.428212f},     // Red Bull
            {-0.000979f, 0.682629f, 0.410743f}, // BMW
            {0.0f, 0.711398f, 0.500397f},       // Midland
            {-0.000999f, 0.786095f, 0.443802f}, // Toro Rosso
            {-0.000717f, 0.74269f, 0.370129f},  // Super Aguri
        };
        const int esperados[11] = {kRenault, kMclaren, kFerrari, kToyota, kWilliams, kHonda,
                                   kRedBull, kBmw,     kMidland, kToroRosso, kSuperAguri};
        bool todos = true;
        for (int i = 0; i < 11; ++i)
            todos = equipoDelOjo(ojos[i]) == esperados[i] && todos;
        comprobar(todos, "cada ojo del piloto da su equipo");
        comprobar(equipoDelOjo(capsula) == kRenault, "el ojo de la prueba (Renault) da Renault");
        const float raro[3] = {0.0f, 0.80f, 0.30f};
        comprobar(equipoDelOjo(raro) == -1, "ojo desconocido: ningun equipo (-1)");
        const float roto[3] = {0.0f, std::nanf(""), 0.36f};
        comprobar(equipoDelOjo(roto) == -1, "ojo que no es un numero: ningun equipo (-1)");
        const float casi[3] = {-0.000539f, 0.707556f + 0.01f, 0.360606f};
        comprobar(equipoDelOjo(casi) == -1, "ojo a 1 cm de Ferrari: ningun equipo");

        const Ajuste base;
        auto igual = [](const Ajuste &a, const Ajuste &b) {
            return a.x == b.x && a.y == b.y && a.z == b.z && a.cabeceo == b.cabeceo && a.fov == b.fov &&
                   a.cerca == b.cerca && a.paso == b.paso;
        };
        // Los de la tabla: la base con su desplazamiento (casco mas visible, volante tapado; z >= -0,32: con la cabeza
        // a 45 grados mas atras entra el arco).
        const Ajuste fe = ajusteDeEquipo(kFerrari);
        comprobar(cerca(fe.x, base.x) && cerca(fe.y, 0.20f) && cerca(fe.z, base.z) && cerca(fe.cabeceo, -12.0f) &&
                      fe.fov == base.fov && fe.cerca == base.cerca,
                  "Ferrari: y 0,20, cabeceo -12 (lo demas, la base)");
        const Ajuste to = ajusteDeEquipo(kToyota);
        comprobar(cerca(to.x, base.x) && cerca(to.y, 0.20f) && cerca(to.z, base.z) && cerca(to.cabeceo, -12.0f) &&
                      to.fov == base.fov && to.cerca == base.cerca,
                  "Toyota: y 0,20, cabeceo -12");
        const Ajuste wi = ajusteDeEquipo(kWilliams);
        comprobar(cerca(wi.x, base.x) && cerca(wi.y, 0.17f) && cerca(wi.z, base.z) && cerca(wi.cabeceo, -10.0f) &&
                      wi.fov == base.fov && wi.cerca == base.cerca,
                  "Williams: y 0,17, cabeceo -10");
        const Ajuste rb = ajusteDeEquipo(kRedBull);
        comprobar(cerca(rb.x, base.x) && cerca(rb.y, 0.20f) && cerca(rb.z, -0.32f) && cerca(rb.cabeceo, -12.0f) &&
                      rb.fov == base.fov && rb.cerca == base.cerca,
                  "Red Bull: y 0,20, z -0,32, cabeceo -12");
        // Los demas, la base tal cual.
        const int sinCambio[7] = {kRenault, kMclaren, kHonda, kBmw, kMidland, kToroRosso, kSuperAguri};
        bool bases = true;
        for (int e : sinCambio)
            bases = igual(ajusteDeEquipo(e), base) && bases;
        comprobar(bases, "Renault, McLaren, Honda, BMW, Midland, Toro Rosso y Super Aguri: la base");
        comprobar(igual(ajusteDeEquipo(-1), base) && igual(ajusteDeEquipo(11), base) &&
                      igual(ajusteDeEquipo(99), base) && igual(ajusteDeEquipo(-7), base),
                  "equipo desconocido (-1, 11, 99, -7): la base");
        bool seguros = true;
        for (int e = 0; e < kEquipos; ++e)
        {
            const Ajuste a = ajusteDeEquipo(e);
            seguros = a.z >= -0.32f - 1e-6f && a.z <= -0.25f && a.y >= 0.15f && a.y <= 0.30f && seguros;
        }
        comprobar(seguros, "todos: z entre -0,32 y -0,25, y entre 0,15 y 0,30 (sin arco ni toma de aire)");
        // El ojo de la T-Cam con el ajuste de Ferrari, desde su ojo del piloto.
        float anclaFe[16];
        std::memcpy(anclaFe, capsula, sizeof(anclaFe));
        std::memcpy(anclaFe, ojos[2], sizeof(ojos[2]));
        float d[16];
        std::memcpy(d, ranura, sizeof(d));
        definir(kTipo, d, anclaFe, sinGlobal, sinGlobal, ajusteDeEquipo(equipoDelOjo(anclaFe)));
        comprobar(cerca(d[1], 0.707556f + 0.20f) && cerca(d[2], 0.360606f - 0.30f),
                  "Ferrari: el ojo de la T-Cam con su ajuste");
    }

    // (d) Herramienta de ajuste: teclas del teclado numerico y tcam.ini.
    {
        Ajuste a;
        const Ajuste serie;
        pulsar(a, Tecla::Arriba);
        comprobar(cerca(a.y, serie.y + serie.paso), "8: arriba un paso");
        pulsar(a, Tecla::Abajo);
        pulsar(a, Tecla::Abajo);
        comprobar(cerca(a.y, serie.y - serie.paso), "2: abajo");
        pulsar(a, Tecla::Derecha);
        comprobar(cerca(a.x, serie.x + serie.paso), "6: a la derecha (+x)");
        pulsar(a, Tecla::Izquierda);
        pulsar(a, Tecla::Izquierda);
        comprobar(cerca(a.x, serie.x - serie.paso), "4: a la izquierda");
        pulsar(a, Tecla::Adelante);
        comprobar(cerca(a.z, serie.z + serie.paso), "7: adelante (+z)");
        pulsar(a, Tecla::Atras);
        pulsar(a, Tecla::Atras);
        comprobar(cerca(a.z, serie.z - serie.paso), "9: atras");
        pulsar(a, Tecla::CabeceoAbajo);
        comprobar(cerca(a.cabeceo, serie.cabeceo - 1.0f), "1: un grado mas hacia abajo");
        pulsar(a, Tecla::CabeceoArriba);
        pulsar(a, Tecla::CabeceoArriba);
        comprobar(cerca(a.cabeceo, serie.cabeceo + 1.0f), "3: hacia arriba");
        pulsar(a, Tecla::FovMas);
        comprobar(cerca(a.fov, serie.fov + 1.0f), "+: un grado mas de FOV");
        pulsar(a, Tecla::FovMenos);
        pulsar(a, Tecla::FovMenos);
        comprobar(cerca(a.fov, serie.fov - 1.0f), "-: menos FOV");
        pulsar(a, Tecla::Paso);
        comprobar(cerca(a.paso, 0.05f), "*: paso de 5 cm");
        pulsar(a, Tecla::Arriba);
        comprobar(cerca(a.y, serie.y - serie.paso + 0.05f), "con el paso de 5 cm");
        pulsar(a, Tecla::Paso);
        comprobar(cerca(a.paso, 0.01f), "*: otra vez 1 cm");
        pulsar(a, Tecla::Reiniciar);
        comprobar(a.x == serie.x && a.y == serie.y && a.z == serie.z && a.cabeceo == serie.cabeceo &&
                      a.fov == serie.fov && a.cerca == serie.cerca && a.paso == serie.paso,
                  "5: los de partida");
        for (int i = 0; i < 400; ++i)
            pulsar(a, Tecla::FovMas);
        comprobar(a.fov <= 120.0f, "FOV con limite");
        for (int i = 0; i < 400; ++i)
            pulsar(a, Tecla::CabeceoAbajo);
        comprobar(a.cabeceo >= -60.0f, "cabeceo con limite");
    }
    {
        Ajuste a;
        comprobar(leerIni("# tcam\r\nx = 0.01\r\ny=0.1\nz = -0.05\ncabeceo = -12.5\nfov = 70\ncerca = 0.08\npaso = 0.05\n", a),
                  "tcam.ini: se lee");
        comprobar(cerca(a.x, 0.01f) && cerca(a.y, 0.1f) && cerca(a.z, -0.05f) && cerca(a.cabeceo, -12.5f) &&
                      cerca(a.fov, 70.0f) && cerca(a.cerca, 0.08f) && cerca(a.paso, 0.05f),
                  "tcam.ini: los siete valores");
        Ajuste b;
        comprobar(leerIni("fov = 64\nbasura\notra = 3\n", b) && cerca(b.fov, 64.0f) && b.cabeceo == Ajuste().cabeceo,
                  "tcam.ini: solo las claves que trae, lo demas de partida");
        Ajuste c;
        comprobar(!leerIni("", c) && !leerIni("nada = 1\n", c) && c.fov == Ajuste().fov, "tcam.ini vacio: nada");
        Ajuste e;
        leerIni("fov = abc\ncerca = 5\n", e);
        comprobar(e.fov == Ajuste().fov && e.cerca <= 1.0f, "tcam.ini: valor malo se ignora, fuera de limite se limita");
        char texto[512];
        Ajuste f;
        f.y = 0.07f;
        f.cabeceo = -11.0f;
        comprobar(escribirIni(texto, sizeof(texto), f) > 0, "tcam.ini: se escribe");
        Ajuste g;
        comprobar(leerIni(texto, g) && cerca(g.y, 0.07f) && cerca(g.cabeceo, -11.0f) && cerca(g.fov, f.fov) &&
                      cerca(g.cerca, f.cerca),
                  "tcam.ini: lo escrito se vuelve a leer igual");
    }

    std::printf("%d pruebas, %d fallos\n", pruebas, fallos);
    return fallos == 0 ? 0 : 1;
}
