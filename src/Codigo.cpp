#include "Codigo.h"

#include <algorithm>
#include <cstdio>

/* ================= EMITIR INSTRUCCIONES ================= */

void Codigo::emitir(int opcode, const std::string& texto, int cuantos, const std::string& tipo,
                    std::initializer_list<int> operandos) {
    if (!alcanzable) return;                      // codigo que nunca se ejecuta: no se escribe
    listado.push_back({(int) bytes.size(), texto, nullptr});
    bytes.push_back((uint8_t) opcode);
    for (int b : operandos) bytes.push_back((uint8_t) (b & 0xFF));
    sacar(cuantos);
    meter(tipo);
    if (opcode == GOTO || (opcode >= IRETURN && opcode <= RETURN)) alcanzable = false;
}

/* Instruccion con operando de 2 bytes (indice del constant pool, sipush...) */
void Codigo::emitir2(int opcode, const std::string& texto, int valor, int cuantos, const std::string& tipo) {
    emitir(opcode, texto, cuantos, tipo, {valor >> 8, valor});
}

void Codigo::sacar(int n) {
    for (int i = 0; i < n && !pila.empty(); i++) pila.pop_back();
}

void Codigo::meter(const std::string& tipo) {
    if (tipo.empty() || tipo == "V") return;
    pila.push_back(tipo == "Z" ? "I" : tipo);
    maxPila = std::max(maxPila, palabras());
}

/* Tamano de la pila en "palabras": un Xet'Xook (double) ocupa 2 */
int Codigo::palabras() const {
    int n = 0;
    for (const std::string& t : pila) n += t == "D" ? 2 : 1;
    return n;
}

/* Despues de "new X / dup / args / invokespecial <init>": el objeto ya esta inicializado */
void Codigo::inicializado(const std::string& marca, const std::string& tipo) {
    for (std::string& t : pila)
        if (t == marca) t = tipo;
}

/* ================= SALTOS ================= */

Codigo::Etiqueta* Codigo::nuevaEtiqueta(const std::string& nombre) {
    etiquetas.push_back(Etiqueta());
    etiquetas.back().nombre = nombre;
    return &etiquetas.back();
}

/* goto / if_icmpge ... hacia una etiqueta (la distancia se llena al final) */
void Codigo::saltar(int opcode, const std::string& nombre, Etiqueta* destino, int cuantos) {
    if (!alcanzable) return;
    listado.push_back({(int) bytes.size(), nombre, destino});
    saltos.push_back({(int) bytes.size(), destino});
    bytes.push_back((uint8_t) opcode);
    bytes.push_back(0);
    bytes.push_back(0);
    sacar(cuantos);
    destino->tieneSaltos = true;
    if (!destino->conPila) {
        destino->pilaEsperada = pila;
        destino->conPila = true;
    }
    if (opcode == GOTO) alcanzable = false;
}

/*
 * Coloca la etiqueta en la posicion actual. localesActuales = tipos de las variables
 * que existen en este punto. Se guarda un frame para el StackMapTable.
 */
void Codigo::marcar(Etiqueta* e, const std::vector<std::string>& localesActuales) {
    e->posicion = (int) bytes.size();
    if (!alcanzable) {
        if (!e->tieneSaltos) {                    // nadie llega aqui: sigue siendo codigo muerto
            listado.push_back({-1, e->nombre + ":  (no se llega)", nullptr});
            return;
        }
        pila = e->pilaEsperada;
        alcanzable = true;
    }
    listado.push_back({-1, e->nombre + ":", nullptr});
    Frame nuevo{localesActuales, pila};
    auto anterior = frames.find((int) bytes.size());
    if (anterior == frames.end() || nuevo.locales.size() < anterior->second.locales.size())
        frames[(int) bytes.size()] = nuevo;
}

/* ================= RESULTADO ================= */

/* Bytes finales: escribe la distancia de cada salto (destino - origen) */
Bytes Codigo::getBytes() const {
    Bytes codigo = bytes;
    for (const auto& s : saltos) {
        int distancia = s.second->posicion - s.first;
        codigo[s.first + 1] = (uint8_t) (distancia >> 8);
        codigo[s.first + 2] = (uint8_t) distancia;
    }
    return codigo;
}

std::vector<std::string> Codigo::getListado() const {
    std::vector<std::string> salida;
    for (const Linea& l : listado) {
        if (l.posicion < 0) { salida.push_back(l.texto); continue; }
        std::string texto = l.texto;
        if (l.destino) texto += " " + std::to_string(l.destino->posicion) + "  // " + l.destino->nombre;
        char numero[16];
        std::snprintf(numero, sizeof numero, "%5d: ", l.posicion);
        salida.push_back(numero + texto);
    }
    return salida;
}
