// Pruebas del bloque puro de la camara orbital (src/f1_overrides.cpp, entre F1ORBITA-PURO-INICIO y -FIN; tarea
// odd/tasks/camara-orbital.md): angulo segun el stick con zona muerta (S7), suavizado y vuelta al soltar (S3), limites
// de 180 y 90 grados (S5, S7), giro de vectores y del marco de la camara, que camaras giran y el stick literal con su
// opcion de invertir (revision-usuario-24nov T6, S4). Uso:
// bash scripts/probar-camara.sh
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "orbita-puro.inc"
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
static float grados(float radianes) { return radianes * 180.0f / orbita::kPi; }

int main()
{
    using namespace orbita;
    // Limites (S5, S7): exteriores hasta 180, cockpit hasta 90.
    comprobar(cerca(grados(kMaximoExterior), 180.0f), "exteriores: 180 grados");
    comprobar(cerca(grados(kMaximoCabina), 90.0f), "cockpit: 90 grados");

    // Eje del informe del mando (byte 4: 0 izquierda, 0x80 centro, 255 derecha) a -1..1.
    comprobar(cerca(eje(0u), -1.0f), "byte 0: -1");
    comprobar(cerca(eje(255u), 1.0f), "byte 255: 1");
    comprobar(std::fabs(eje(0x80u)) < 0.01f && std::fabs(eje(0x7Fu)) < 0.01f, "centro: casi 0");
    comprobar(eje(0x40u) < -0.45f && eje(0x40u) > -0.55f, "byte 0x40: media izquierda");
    comprobar(eje(0xC0u) > 0.45f && eje(0xC0u) < 0.55f, "byte 0xC0: media derecha");

    // S7: progresivo, con zona muerta pequena.
    comprobar(kZonaMuerta > 0.0f && kZonaMuerta <= 0.2f, "zona muerta pequena (hasta 0,2)");
    comprobar(objetivo(0.0f, kMaximoExterior) == 0.0f, "sin stick: detras del coche");
    comprobar(objetivo(kZonaMuerta * 0.9f, kMaximoExterior) == 0.0f, "dentro de la zona muerta: 0");
    comprobar(objetivo(-kZonaMuerta * 0.9f, kMaximoCabina) == 0.0f, "dentro de la zona muerta (izquierda): 0");
    comprobar(objetivo(eje(0x80u), kMaximoExterior) == 0.0f, "el centro del mando cae en la zona muerta");
    comprobar(cerca(objetivo(1.0f, kMaximoExterior), kMaximoExterior), "a tope a la derecha: 180");
    comprobar(cerca(objetivo(-1.0f, kMaximoExterior), -kMaximoExterior), "a tope a la izquierda: -180");
    comprobar(cerca(objetivo(1.0f, kMaximoCabina), kMaximoCabina), "cockpit a tope: 90");
    comprobar(cerca(objetivo(-1.0f, kMaximoCabina), -kMaximoCabina), "cockpit a tope a la izquierda: -90");
    comprobar(cerca(objetivo(1.5f, kMaximoExterior), kMaximoExterior), "mas alla de 1: se queda en el maximo");
    comprobar(cerca(objetivo(eje(255u), kMaximoCabina), kMaximoCabina), "byte 255 en el cockpit: 90");
    {
        const float justo = objetivo(kZonaMuerta + 0.01f, kMaximoExterior);
        comprobar(justo > 0.0f && grados(justo) < 5.0f, "al salir de la zona muerta empieza cerca de 0 (sin salto)");
        const float medio = objetivo(0.5f, kMaximoExterior), tres = objetivo(0.75f, kMaximoExterior);
        comprobar(medio > 0.0f && medio < tres && tres < kMaximoExterior, "crece con el stick");
        comprobar(cerca(medio, kMaximoExterior * (0.5f - kZonaMuerta) / (1.0f - kZonaMuerta)), "lineal tras la zona muerta");
        comprobar(cerca(objetivo(-0.5f, kMaximoExterior), -medio), "simetrico");
        float anterior = -10.0f;
        bool monotono = true;
        for (int k = 0; k <= 255; ++k)
        {
            const float a = objetivo(eje(static_cast<uint8_t>(k)), kMaximoExterior);
            monotono = monotono && a >= anterior && std::fabs(a) <= kMaximoExterior + 1e-5f;
            anterior = a;
        }
        comprobar(monotono, "los 256 valores del byte: creciente y dentro de +-180");
    }

    // limitar: al pasar de una exterior girada a la del cockpit.
    comprobar(cerca(limitar(kPi, kMaximoCabina), kMaximoCabina), "180 en el cockpit: 90");
    comprobar(cerca(limitar(-kPi, kMaximoCabina), -kMaximoCabina), "-180 en el cockpit: -90");
    comprobar(cerca(limitar(0.3f, kMaximoCabina), 0.3f), "dentro: igual");

    // Suavizado (S3, S7): se acerca sin saltar, llega y no se pasa.
    comprobar(suavizar(0.0f, 1.0f, 0.0f) == 0.0f, "sin tiempo: no se mueve");
    {
        const float a = suavizar(0.0f, kMaximoExterior, 1.0f / 60.0f);
        comprobar(a > 0.0f && a < kMaximoExterior * 0.5f, "un fotograma: avanza, pero no de golpe");
        float b = 0.0f;
        for (int i = 0; i < 60; ++i)
            b = suavizar(b, kMaximoExterior, 1.0f / 60.0f);
        comprobar(cerca(b, kMaximoExterior, 1e-3f), "en un segundo llega");
        float c = 0.0f, d = 0.0f;
        for (int i = 0; i < 6; ++i)
            c = suavizar(c, 1.0f, 1.0f / 60.0f);
        d = suavizar(0.0f, 1.0f, 0.1f);
        comprobar(cerca(c, d, 1e-4f), "no depende de los fotogramas por segundo");
        comprobar(suavizar(0.0f, 1.0f, 10.0f) <= 1.0f && suavizar(0.0f, 1.0f, 10.0f) > 0.9f,
                  "un paso enorme (carga) se limita y no se pasa");
        comprobar(suavizar(0.0f, 1.0f, -1.0f) == 0.0f, "tiempo negativo: no se mueve");
    }

    // Estado por jugador: soltar vuelve detras (S3), mirar atras lo quita (sin orbita mientras se mantiene).
    {
        Estado e;
        for (int i = 0; i < 120; ++i)
            paso(e, 1.0f, kMaximoExterior, 1.0f / 60.0f, false);
        comprobar(cerca(e.angulo, kMaximoExterior, 1e-3f), "stick a tope 2 s: 180");
        paso(e, 0.0f, kMaximoExterior, 1.0f / 60.0f, false);
        comprobar(e.angulo < kMaximoExterior && e.angulo > kMaximoExterior * 0.5f, "al soltar, vuelve poco a poco");
        for (int i = 0; i < 120; ++i)
            paso(e, 0.0f, kMaximoExterior, 1.0f / 60.0f, false);
        comprobar(e.angulo == 0.0f, "y acaba detras del coche (0 exacto)");
        for (int i = 0; i < 120; ++i)
            paso(e, -1.0f, kMaximoExterior, 1.0f / 60.0f, false);
        paso(e, -1.0f, kMaximoExterior, 1.0f / 60.0f, true);
        comprobar(e.angulo == 0.0f, "mirar atras: sin giro al momento");
        paso(e, 1.0f, kMaximoCabina, 1.0f / 60.0f, false);
        comprobar(e.angulo > 0.0f && e.angulo < kMaximoCabina, "tras mirar atras sigue desde 0, suave");
        Estado f;
        for (int i = 0; i < 120; ++i)
            paso(f, 1.0f, kMaximoExterior, 1.0f / 60.0f, false);
        paso(f, 1.0f, kMaximoCabina, 1.0f / 60.0f, false);
        comprobar(f.angulo <= kMaximoCabina + 1e-6f, "de una exterior a 180 al cockpit: no pasa de 90");
        Estado g;
        paso(g, 0.5f, kMaximoCabina, 0.0f, false);
        comprobar(g.angulo == 0.0f, "sin tiempo, sin giro");
    }

    // Giro de vectores (Rodrigues) alrededor de un eje unitario.
    {
        const float arriba[3] = {0.0f, 1.0f, 0.0f};
        float v[3] = {0.0f, 0.0f, 1.0f};
        girar(v, arriba, kPi * 0.5f);
        comprobar(cerca(v[0], 1.0f) && cerca(v[1], 0.0f) && cerca(v[2], 0.0f), "z girado 90 en y: x");
        float w[3] = {0.0f, 0.0f, 1.0f};
        girar(w, arriba, kPi);
        comprobar(cerca(w[0], 0.0f) && cerca(w[2], -1.0f), "180: al reves");
        float u[3] = {0.3f, 2.0f, -0.4f};
        girar(u, arriba, 1.234f);
        comprobar(cerca(u[1], 2.0f) && cerca(std::sqrt(u[0] * u[0] + u[2] * u[2]), 0.5f),
                  "conserva la altura y la distancia (solo gira alrededor)");
        float z[3] = {0.3f, 2.0f, -0.4f};
        girar(z, arriba, 0.0f);
        comprobar(z[0] == 0.3f && z[1] == 2.0f && z[2] == -0.4f, "0 grados: igual");
        const float inclinado[3] = {0.0f, 0.8f, 0.6f};
        float p[3] = {0.0f, 0.8f, 0.6f};
        girar(p, inclinado, 2.0f);
        comprobar(cerca(p[0], 0.0f) && cerca(p[1], 0.8f) && cerca(p[2], 0.6f), "el propio eje no cambia");
    }

    // Marco de la camara (filas: derecha, arriba, delante, posicion; como vista + 0x90 del juego).
    {
        // Camara 5 m detras y 2 m encima del coche en (10, 0, 20), mirando hacia +z.
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 2, 15, 1};
        const float coche[3] = {10.0f, 0.0f, 20.0f}, arriba[3] = {0.0f, 1.0f, 0.0f};
        girarMarco(m, coche, arriba, kPi);
        comprobar(cerca(m[12], 10.0f) && cerca(m[13], 2.0f) && cerca(m[14], 25.0f), "180: delante del coche, misma altura");
        comprobar(cerca(m[8], 0.0f) && cerca(m[10], -1.0f), "y mirando hacia el coche (-z)");
        comprobar(cerca(m[0], -1.0f) && cerca(m[5], 1.0f), "derecha al reves, arriba igual");
        comprobar(m[3] == 0.0f && m[7] == 0.0f && m[11] == 0.0f && m[15] == 1.0f, "las w no cambian");
        float n[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 2, 15, 1};
        girarMarco(n, coche, arriba, kPi * 0.5f);
        const float dx = n[12] - coche[0], dz = n[14] - coche[2];
        comprobar(cerca(std::sqrt(dx * dx + dz * dz), 5.0f) && cerca(n[13], 2.0f), "90: a la misma distancia del coche");
        comprobar(cerca(n[8] * -dx + n[10] * -dz, 5.0f, 1e-3f), "y sigue mirando al coche");
        // Cockpit: el ojo como pivote, la cabeza gira y el ojo no se mueve.
        float c[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 3, 1, 4, 1};
        const float ojo[3] = {3.0f, 1.0f, 4.0f};
        girarMarco(c, ojo, arriba, kMaximoCabina);
        comprobar(cerca(c[12], 3.0f) && cerca(c[13], 1.0f) && cerca(c[14], 4.0f), "cockpit: el ojo se queda");
        comprobar(cerca(c[8], 1.0f) && cerca(c[10], 0.0f), "y mira 90 grados a un lado");
        float s[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 3, 1, 4, 1};
        const float copia[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 3, 1, 4, 1};
        girarMarco(s, ojo, arriba, 0.0f);
        bool igual = true;
        for (int i = 0; i < 16; ++i)
            igual = igual && s[i] == copia[i];
        comprobar(igual, "angulo 0: el marco no cambia (la camara del juego tal cual)");
    }

    // El informe del mando de cada jugador (verificacion de v130, A1 y A2).
    {
        Mando m;
        leer(m, 0xFFu, false, true, true, 4u);
        comprobar(cerca(m.eje, 1.0f) && m.libre && !m.atras && !m.pausa && m.leido, "conduciendo: el stick a tope cuenta");
        leer(m, 0xFFu, true, true, true, 4u);
        comprobar(m.atras, "R1 del juego: mirar atras");
        sinDatos(m);
        comprobar(m.eje == 0.0f && !m.atras && m.libre, "A2: sin informe (v0 = 0, mando desconectado) el stick queda en reposo");
        leer(m, 0x00u, false, false, true, 4u);
        comprobar(!m.libre && !m.pausa, "A1: en el garaje (sin conducir, sin pausa) no se conduce");
        leer(m, 0x80u, false, false, true, 3u);
        comprobar(m.pausa && !m.libre, "pausa: la camara se queda");
        // A1: sin conducir el angulo no sigue al stick (vuelve a 0), como lo usa orbitaVista.
        Estado e;
        for (int i = 0; i < 120; ++i)
            paso(e, 1.0f, kMaximoExterior, 1.0f / 60.0f, false);
        leer(m, 0xFFu, false, false, true, 4u);
        for (int i = 0; i < 120; ++i)
            paso(e, m.libre ? m.eje : 0.0f, kMaximoExterior, 1.0f / 60.0f, m.libre && m.atras);
        comprobar(e.angulo == 0.0f, "A1: fuera de la conduccion el stick a tope no gira (vuelve a 0)");
        // A1: la camara de cada jugador se olvida fuera de la carrera (menu, salir o reiniciar desde la pausa).
        comprobar(olvidar(false, 4u), "sin partida: se olvida");
        comprobar(olvidar(true, 0u) && olvidar(true, 6u), "servidor 0 y 6 (fuera de la carrera): se olvida");
        comprobar(!olvidar(true, 4u), "en marcha: se queda");
        comprobar(!olvidar(true, 3u), "en pausa: se queda (el angulo detras del menu)");
    }

    // revision-usuario-24nov T6 (S4): el stick derecho literal. Signo del angulo como antes (positivo = la vista gira
    // a la derecha: en las exteriores la camara pasa al lado izquierdo del coche; en las de cabina la cabeza mira a la
    // derecha). Stick: x (-1 izquierda .. 1 derecha) e y (-1 atras .. 1 adelante).
    {
        const float izq = objetivoExterior(-1.0f, 0.0f, false, 0.0f), der = objetivoExterior(1.0f, 0.0f, false, 0.0f);
        comprobar(cerca(grados(izq), 90.0f, 1e-3f), "exterior, stick a la izquierda: la camara va a la izquierda del coche (+90)");
        comprobar(cerca(grados(der), -90.0f, 1e-3f), "exterior, stick a la derecha: a la derecha del coche (-90)");
        const float atras = objetivoExterior(0.0f, -1.0f, false, 0.0f);
        comprobar(cerca(std::fabs(grados(atras)), 180.0f, 1e-3f), "exterior, stick atras: mira hacia atras (180)");
        comprobar(objetivoExterior(0.0f, 1.0f, false, 0.0f) == 0.0f, "exterior, stick adelante: detras del coche (0)");
        comprobar(objetivoExterior(0.0f, 0.0f, false, 0.5f) == 0.0f, "exterior, sin stick: 0 (vuelve)");
        comprobar(objetivoExterior(kZonaMuerta * 0.6f, -kZonaMuerta * 0.6f, false, 0.0f) == 0.0f,
                  "exterior, dentro de la zona muerta (las dos direcciones): 0");
        comprobar(objetivoExterior(eje(0x80u), -eje(0x80u), false, 0.0f) == 0.0f, "el centro del mando: 0");
        const float diagonal = objetivoExterior(-0.7071f, -0.7071f, false, 0.0f);
        comprobar(cerca(grados(diagonal), 135.0f, 0.1f), "exterior, atras a la izquierda: 135");
        // S7: progresivo con la inclinacion.
        const float medio = objetivoExterior(-0.5f, 0.0f, false, 0.0f);
        comprobar(medio > 0.0f && medio < izq, "exterior, media izquierda: menos giro que a tope");
        comprobar(cerca(medio, 0.5f * kPi * (0.5f - kZonaMuerta) / (1.0f - kZonaMuerta), 1e-4f),
                  "exterior: lineal tras la zona muerta");
        // Atras con el angulo ya a un lado: sigue por ese lado (sin cruzar por delante del coche).
        comprobar(objetivoExterior(0.01f, -1.0f, false, 1.0f) > 3.0f, "atras desde la izquierda: +180 aunque x tiemble a la derecha");
        comprobar(objetivoExterior(-0.01f, -1.0f, false, -1.0f) < -3.0f, "atras desde la derecha: -180 aunque x tiemble a la izquierda");
        // Invertido: izquierda y derecha cambian; atras sigue mirando atras.
        comprobar(cerca(objetivoExterior(-1.0f, 0.0f, true, 0.0f), der, 1e-5f), "invertido: stick a la izquierda = antes a la derecha");
        comprobar(cerca(objetivoExterior(1.0f, 0.0f, true, 0.0f), izq, 1e-5f), "invertido: stick a la derecha = antes a la izquierda");
        comprobar(cerca(std::fabs(grados(objetivoExterior(0.0f, -1.0f, true, 0.0f))), 180.0f, 1e-3f),
                  "invertido: atras sigue mirando atras");
        // Cabina (cockpit, encima del casco, morro, T-Cam): la cabeza mira hacia el stick, hasta 90.
        comprobar(cerca(grados(objetivoCabina(1.0f, false)), 90.0f, 1e-3f), "cabina, stick a la derecha: mira a la derecha (+90)");
        comprobar(cerca(grados(objetivoCabina(-1.0f, false)), -90.0f, 1e-3f), "cabina, stick a la izquierda: mira a la izquierda (-90)");
        comprobar(cerca(objetivoCabina(0.5f, false), objetivo(0.5f, kMaximoCabina)), "cabina: progresivo como antes");
        comprobar(cerca(objetivoCabina(1.0f, true), -objetivoCabina(1.0f, false)), "cabina invertida: al reves");
        // T-Cam: detras del casco, a 90 grados la cabeza da contra el arco y la toma de aire (logs/revision/
        // orbita-literal.png): hasta 45, progresivo hasta ese maximo.
        comprobar(cerca(grados(kMaximoTcam), 45.0f, 1e-3f), "T-Cam: hasta 45 grados");
        comprobar(maximoDe(true, false) == kMaximoExterior && maximoDe(false, false) == kMaximoCabina &&
                      maximoDe(false, true) == kMaximoTcam,
                  "maximo: exteriores 180, cabina 90, T-Cam 45");
        comprobar(cerca(grados(objetivoCabina(1.0f, false, kMaximoTcam)), 45.0f, 1e-3f) &&
                      cerca(grados(objetivoCabina(-1.0f, true, kMaximoTcam)), 45.0f, 1e-3f),
                  "T-Cam a tope: 45 (invertida, al otro lado)");
        comprobar(cerca(objetivoCabina(0.5f, false, kMaximoTcam), objetivo(0.5f, kMaximoTcam)), "T-Cam: progresivo");
        // Cabina, stick atras: el mirar atras del juego (R1); a los lados o poco atras, no.
        comprobar(miraAtrasCabina(0.0f, -1.0f) && miraAtrasCabina(0.3f, -0.6f), "cabina, stick atras: mira atras");
        comprobar(!miraAtrasCabina(0.0f, -0.3f), "cabina, poco atras: no");
        comprobar(!miraAtrasCabina(-0.9f, -0.6f) && !miraAtrasCabina(1.0f, 0.0f), "cabina, mas a un lado que atras: no");
        comprobar(!miraAtrasCabina(0.0f, 1.0f) && !miraAtrasCabina(eje(0x80u), -eje(0x80u)), "cabina, adelante o en reposo: no");
        // pasoHacia: como paso, con el angulo ya elegido; paso sigue igual (PRESERVE).
        Estado e, f;
        for (int i = 0; i < 120; ++i)
        {
            paso(e, 1.0f, kMaximoExterior, 1.0f / 60.0f, false);
            pasoHacia(f, objetivo(1.0f, kMaximoExterior), kMaximoExterior, 1.0f / 60.0f, false);
        }
        comprobar(e.angulo == f.angulo, "pasoHacia(objetivo(x)) = paso(x)");
        pasoHacia(f, kPi, kMaximoCabina, 1.0f / 60.0f, false);
        comprobar(f.angulo <= kMaximoCabina + 1e-6f, "pasoHacia limita al maximo de la camara");
        pasoHacia(f, 1.0f, kMaximoCabina, 1.0f / 60.0f, true);
        comprobar(f.angulo == 0.0f, "pasoHacia con mirar atras: 0 al momento");
        // El eje vertical del informe (byte 5: 0 arriba, 255 abajo) pasa a y (1 adelante .. -1 atras).
        Mando m;
        leer(m, 0x80u, 0xFFu, false, true, true, 4u);
        comprobar(cerca(m.ejeY, -1.0f) && std::fabs(m.eje) < 0.01f && m.libre, "byte 5 a 255: stick atras (y = -1)");
        leer(m, 0x00u, 0x00u, false, true, true, 4u);
        comprobar(cerca(m.ejeY, 1.0f) && cerca(m.eje, -1.0f), "byte 5 a 0: adelante; byte 4 a 0: izquierda");
        leer(m, 0xFFu, true, true, true, 4u);
        comprobar(std::fabs(m.ejeY) < 0.01f && cerca(m.eje, 1.0f), "leer sin el eje vertical: y en reposo (PRESERVE)");
        leer(m, 0x80u, 0xFFu, true, true, true, 4u);
        sinDatos(m);
        comprobar(m.ejeY == 0.0f && m.eje == 0.0f, "A2: sin informe, los dos ejes en reposo");
    }

    // camara-orbital T5 (S8): persecucion invertida de serie, como al principio (T2: angulo = objetivo(x), stick a la
    // derecha = positivo, la camara al lado izquierdo del coche); invertir_stick_derecho = 1, literal; de cabina
    // (cockpit, casco, morro, T-Cam) siempre literal, con la opcion a 0 o a 1.
    {
        comprobar(invertidoDe(true, false) && !invertidoDe(true, true), "S8: persecucion invertida con 0, literal con 1");
        comprobar(!invertidoDe(false, false) && !invertidoDe(false, true), "S8: cabina nunca invertida (opcion 0 y 1)");
        const auto persecucion = [](float x, float y, bool opcion)
        { return objetivoExterior(x, y, invertidoDe(true, opcion), 0.0f); };
        const auto cabina = [](float x, bool opcion, float maximo)
        { return objetivoCabina(x, invertidoDe(false, opcion), maximo); };
        comprobar(cerca(grados(persecucion(1.0f, 0.0f, false)), 90.0f, 1e-3f) && objetivo(1.0f, kMaximoExterior) > 0.0f,
                  "S8: persecucion de serie, stick a la derecha: +90 (el mismo signo que al principio)");
        comprobar(cerca(grados(persecucion(-1.0f, 0.0f, false)), -90.0f, 1e-3f) && objetivo(-1.0f, kMaximoExterior) < 0.0f,
                  "S8: persecucion de serie, stick a la izquierda: -90 (como al principio)");
        comprobar(cerca(persecucion(-0.5f, 0.0f, false), -persecucion(-0.5f, 0.0f, true), 1e-5f) &&
                      persecucion(-0.5f, 0.0f, false) < 0.0f,
                  "S8: persecucion de serie, media izquierda: progresivo y al reves que con la opcion");
        comprobar(cerca(grados(persecucion(1.0f, 0.0f, true)), -90.0f, 1e-3f) &&
                      cerca(grados(persecucion(-1.0f, 0.0f, true)), 90.0f, 1e-3f),
                  "S8: persecucion con invertir = 1: literal (izquierda +90, derecha -90)");
        comprobar(cerca(std::fabs(grados(persecucion(0.0f, -1.0f, false))), 180.0f, 1e-3f) &&
                      cerca(std::fabs(grados(persecucion(0.0f, -1.0f, true))), 180.0f, 1e-3f),
                  "S8: persecucion, atras mira atras con 0 y con 1");
        const float maximos[2] = {kMaximoCabina, kMaximoTcam};
        for (const float maximo : maximos)
        {
            const float tope = grados(maximo);
            comprobar(cerca(grados(cabina(1.0f, false, maximo)), tope, 1e-3f) &&
                          cerca(grados(cabina(1.0f, true, maximo)), tope, 1e-3f),
                      "S8: cabina/T-Cam, stick a la derecha: mira a la derecha con 0 y con 1");
            comprobar(cerca(grados(cabina(-1.0f, false, maximo)), -tope, 1e-3f) &&
                          cerca(grados(cabina(-1.0f, true, maximo)), -tope, 1e-3f),
                      "S8: cabina/T-Cam, stick a la izquierda: mira a la izquierda con 0 y con 1");
            comprobar(cabina(0.4f, false, maximo) == cabina(0.4f, true, maximo),
                      "S8: cabina/T-Cam, la opcion no cambia nada (a medias)");
        }
    }

    std::printf("%d pruebas, %d fallos\n", pruebas, fallos);
    return fallos == 0 ? 0 : 1;
}
