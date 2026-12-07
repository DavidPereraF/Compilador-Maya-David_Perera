#include "ArchivoClass.h"

#include <cstring>

/* Tipos de entrada del constant pool */
enum { UTF8 = 1, INTEGER = 3, DOUBLE = 6, CLASS = 7, STRING = 8, FIELDREF = 9, METHODREF = 10, NAME_AND_TYPE = 12 };

/* La JVM guarda los numeros en "big endian": primero el byte mas grande */
static void u1(Bytes& b, unsigned x) { b.push_back((uint8_t) x); }
static void u2(Bytes& b, unsigned x) { u1(b, x >> 8); u1(b, x); }
static void u4(Bytes& b, uint32_t x) { u2(b, x >> 16); u2(b, x & 0xFFFF); }
static void agregar(Bytes& b, const Bytes& otros) { b.insert(b.end(), otros.begin(), otros.end()); }

/* ================= CONSTANT POOL ================= */

/* Agrega una entrada (si ya existe, regresa su numero). Un double ocupa 2 lugares. */
int ArchivoClass::entrada(const std::string& clave, const Bytes& bytes, int lugares) {
    auto existe = indices.find(clave);
    if (existe != indices.end()) return existe->second;
    pool.push_back(bytes);
    int indice = siguienteIndice;
    siguienteIndice += lugares;
    indices[clave] = indice;
    return indice;
}

int ArchivoClass::utf8(const std::string& texto) {
    Bytes b;
    u1(b, UTF8);
    u2(b, (unsigned) texto.size());                    // largo en bytes (el texto ya viene en UTF-8)
    b.insert(b.end(), texto.begin(), texto.end());
    return entrada("U:" + texto, b, 1);
}

int ArchivoClass::entero(int valor) {
    Bytes b;
    u1(b, INTEGER);
    u4(b, (uint32_t) valor);
    return entrada("I:" + std::to_string(valor), b, 1);
}

int ArchivoClass::decimal(double valor) {
    uint64_t bits;
    std::memcpy(&bits, &valor, sizeof bits);           // los 8 bytes del double (formato IEEE 754)
    Bytes b;
    u1(b, DOUBLE);
    u4(b, (uint32_t) (bits >> 32));
    u4(b, (uint32_t) bits);
    return entrada("D:" + std::to_string(bits), b, 2);
}

int ArchivoClass::clase(const std::string& nombreInterno) {
    int nombre = utf8(nombreInterno);
    Bytes b;
    u1(b, CLASS);
    u2(b, nombre);
    return entrada("C:" + nombreInterno, b, 1);
}

int ArchivoClass::cadena(const std::string& texto) {
    int valor = utf8(texto);
    Bytes b;
    u1(b, STRING);
    u2(b, valor);
    return entrada("S:" + texto, b, 1);
}

int ArchivoClass::nombreYTipo(const std::string& nombre, const std::string& descriptor) {
    int n = utf8(nombre), t = utf8(descriptor);
    Bytes b;
    u1(b, NAME_AND_TYPE);
    u2(b, n);
    u2(b, t);
    return entrada("NT:" + nombre + ":" + descriptor, b, 1);
}

int ArchivoClass::campo(const std::string& clase_, const std::string& nombre, const std::string& descriptor) {
    int c = clase(clase_), nt = nombreYTipo(nombre, descriptor);
    Bytes b;
    u1(b, FIELDREF);
    u2(b, c);
    u2(b, nt);
    return entrada("F:" + clase_ + "." + nombre + ":" + descriptor, b, 1);
}

int ArchivoClass::metodo(const std::string& clase_, const std::string& nombre, const std::string& descriptor) {
    int c = clase(clase_), nt = nombreYTipo(nombre, descriptor);
    Bytes b;
    u1(b, METHODREF);
    u2(b, c);
    u2(b, nt);
    return entrada("M:" + clase_ + "." + nombre + ":" + descriptor, b, 1);
}

std::string ArchivoClass::interno(const std::string& descriptor) {
    return descriptor[0] == 'L' ? descriptor.substr(1, descriptor.size() - 2) : descriptor;
}

/* ================= CAMPOS Y METODOS ================= */

void ArchivoClass::agregarCampo(int flags, const std::string& nombre, const std::string& descriptor) {
    int n = utf8(nombre), t = utf8(descriptor);
    Bytes b;
    u2(b, flags);
    u2(b, n);
    u2(b, t);
    u2(b, 0);                                    // sin atributos
    campos.push_back(b);
}

/* Agrega un metodo con su bytecode */
void ArchivoClass::agregarMetodo(int flags, const std::string& nombre, const std::string& descriptor,
                                 const Codigo& codigo, int maxVariables) {
    int n = utf8(nombre), t = utf8(descriptor), atributoCode = utf8("Code");
    Bytes instrucciones = codigo.getBytes();
    Bytes mapa = stackMapTable(codigo);          // vacio si el metodo no tiene saltos
    Bytes b;
    u2(b, flags);
    u2(b, n);
    u2(b, t);
    u2(b, 1);                                    // 1 atributo: Code
    u2(b, atributoCode);
    u4(b, 12 + instrucciones.size() + mapa.size());   // largo del atributo Code
    u2(b, codigo.getMaxPila());                  // max_stack
    u2(b, maxVariables);                         // max_locals
    u4(b, instrucciones.size());                 // code_length
    agregar(b, instrucciones);                   // el bytecode
    u2(b, 0);                                    // sin tabla de excepciones
    u2(b, mapa.empty() ? 0 : 1);                 // atributos del Code
    agregar(b, mapa);
    metodos.push_back(b);
}

/*
 * STACKMAPTABLE: un "frame" por cada lugar al que se salta (inicio del ciclo, fin del if...).
 * Dice el tipo de cada variable y de cada valor en la pila en ese punto, para que la JVM
 * verifique el codigo sin recorrer todos los caminos. Se usa el formato full_frame (255).
 */
Bytes ArchivoClass::stackMapTable(const Codigo& codigo) {
    if (codigo.getFrames().empty()) return {};
    int nombre = utf8("StackMapTable");

    Bytes entradas;
    u2(entradas, codigo.getFrames().size());
    int anterior = -1;
    for (const auto& [posicion, frame] : codigo.getFrames()) {
        u1(entradas, 255);                                           // full_frame
        u2(entradas, anterior < 0 ? posicion : posicion - anterior - 1);
        u2(entradas, frame.locales.size());
        for (const std::string& t : frame.locales) tipoVerificacion(entradas, t);
        u2(entradas, frame.pila.size());
        for (const std::string& t : frame.pila) tipoVerificacion(entradas, t);
        anterior = posicion;
    }
    Bytes b;
    u2(b, nombre);
    u4(b, entradas.size());
    agregar(b, entradas);
    return b;
}

/* Como se escribe cada tipo en un frame */
void ArchivoClass::tipoVerificacion(Bytes& b, const std::string& t) {
    if (t == "I" || t == "Z") u1(b, 1);                              // Integer
    else if (t == "D") u1(b, 3);                                     // Double (ocupa 2 casillas)
    else if (t == "null") u1(b, 5);                                  // Null
    else if (t.rfind("U:", 0) == 0) {                                // objeto creado con new, sin constructor aun
        u1(b, 8);
        u2(b, std::stoi(t.substr(2)));
    } else {                                                         // Object: clase o arreglo
        u1(b, 7);
        u2(b, clase(interno(t)));
    }
}

/* ================= ARCHIVO COMPLETO ================= */

Bytes ArchivoClass::generar(int flags, const std::string& nombreClase, const std::string& archivoFuente) {
    int estaClase = clase(nombreClase);
    int padre = clase("java/lang/Object");
    int atributoFuente = utf8("SourceFile");
    int fuente = utf8(archivoFuente);

    Bytes b;
    u4(b, 0xCAFEBABE);                           // numero magico
    u2(b, 0);                                    // version menor
    u2(b, 52);                                   // version mayor: Java 8
    u2(b, siguienteIndice);                      // tamano del constant pool
    for (const Bytes& e : pool) agregar(b, e);
    u2(b, flags);                                // ACC_PUBLIC (opcional) | ACC_SUPER
    u2(b, estaClase);
    u2(b, padre);
    u2(b, 0);                                    // interfaces
    u2(b, campos.size());
    for (const Bytes& c : campos) agregar(b, c);
    u2(b, metodos.size());
    for (const Bytes& m : metodos) agregar(b, m);
    u2(b, 1);                                    // 1 atributo: SourceFile
    u2(b, atributoFuente);
    u4(b, 2);
    u2(b, fuente);
    return b;
}
