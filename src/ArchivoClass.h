#pragma once
/*
 * ARCHIVO .class
 *
 * Arma los bytes de un archivo .class tal como los pide la especificacion
 * de la JVM (capitulo 4 de "The Java Virtual Machine Specification"):
 *
 *   CAFEBABE            numero magico (todo .class empieza asi)
 *   version             52 = Java 8 (lo puede ejecutar cualquier JVM 8 o mas nueva)
 *   constant pool       tabla con todos los textos, nombres y numeros que usa el programa
 *   flags, clase, padre public class X extends Object
 *   campos              las variables de la clase
 *   metodos             cada uno con su bytecode (atributo "Code") y su StackMapTable
 *   atributos           SourceFile = nombre del archivo .maya
 */
#include <map>
#include <string>
#include <vector>

#include "Codigo.h"

class ArchivoClass {
public:
    /* ---------- constant pool (si la entrada ya existe, regresa su numero) ---------- */
    int utf8(const std::string& texto);
    int entero(int valor);
    int decimal(double valor);
    int clase(const std::string& nombreInterno);                       // "java/lang/System" o "[I"
    int cadena(const std::string& texto);                              // un literal "..."
    int campo(const std::string& clase, const std::string& nombre, const std::string& descriptor);
    int metodo(const std::string& clase, const std::string& nombre, const std::string& descriptor);

    /* Nombre interno de una clase a partir de su descriptor: LPersona; -> Persona   [I -> [I */
    static std::string interno(const std::string& descriptor);

    /* ---------- campos, metodos y archivo completo ---------- */
    void agregarCampo(int flags, const std::string& nombre, const std::string& descriptor);
    void agregarMetodo(int flags, const std::string& nombre, const std::string& descriptor, const Codigo& codigo,
                       int maxVariables);
    Bytes generar(int flags, const std::string& nombreClase, const std::string& archivoFuente);

private:
    std::vector<Bytes> pool;
    std::map<std::string, int> indices;
    int siguienteIndice = 1;              // el constant pool empieza en 1
    std::vector<Bytes> campos;
    std::vector<Bytes> metodos;

    int entrada(const std::string& clave, const Bytes& bytes, int lugares);
    int nombreYTipo(const std::string& nombre, const std::string& descriptor);
    Bytes stackMapTable(const Codigo& codigo);
    void tipoVerificacion(Bytes& b, const std::string& t);
};
