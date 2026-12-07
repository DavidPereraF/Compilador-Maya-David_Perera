#pragma once
/*
 * TABLA DE SIMBOLOS
 *
 * Guarda todo lo que tiene nombre en el programa maya:
 *   - CLASES   (Xook)              con sus campos, constructores y metodos
 *   - CAMPOS   (variables de la clase)
 *   - METODOS  (nombre, parametros, tipo de retorno, si es Wa'atal)
 *   - VARIABLES LOCALES y PARAMETROS, con su casilla (slot) en la JVM, por alcances { }
 *
 * Los tipos se guardan como "descriptores" de la JVM:
 *   I = MúulXook (int)   D = Xet'Xook (double)   Z = Jaajil (boolean)
 *   Ljava/lang/String; = Jok'enjok'   LPersona; = Persona   [I = MúulXook[]   V = Jool
 */
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "Nodo.h"

using Errores = std::vector<std::string>;

class TablaSimbolos {
public:
    static const std::string INT, DOUBLE, BOOL, VOID, STRING, NULO;

    struct Metodo;
    struct Campo;

    struct Clase {
        std::string nombreMaya, nombre;        // nombre = sin acentos (nombre del .class)
        antlr4::Token* token = nullptr;
        Nodo nodo;
        bool publica = false;
        std::vector<Campo*> campos;
        std::vector<Metodo*> metodos;
        std::vector<Metodo*> constructores;
        std::string descriptor() const { return "L" + nombre + ";"; }
        Metodo* principal() const;
    };

    struct Campo {
        std::string nombreMaya, nombre;
        antlr4::Token* token = nullptr;
        Nodo tipoNodo, inicial;                // inicial = valor inicial (o vacio)
        std::string tipo;
        bool estatico = false, privado = false;
        Clase* clase = nullptr;
    };

    struct Metodo {
        std::string nombreMaya;
        std::string nombre;                    // nombre en el .class ("main", "<init>", ...)
        antlr4::Token* token = nullptr;
        Nodo nodo;
        bool constructor = false;
        bool estatico = false, privado = false, esPrincipal = false;
        std::string retorno = VOID;
        std::vector<std::string> parametros;
        std::vector<std::string> nombresParametros;
        std::vector<antlr4::Token*> tokensParametros;
        Clase* clase = nullptr;
        std::string descriptor() const;
        std::string firmaMaya() const;
    };

    /* Variable local o parametro: tipo y casilla en la JVM */
    struct Local {
        std::string nombre, tipo;
        int casilla;
    };

    /* Una fila para imprimir la tabla completa (opcion -tabla) */
    struct Fila {
        std::string categoria, nombre, tipo, ambito, detalle;
        size_t linea;
    };

    /* ---------- nombres ---------- */
    static std::string clave(const std::string& nombre);
    static std::string nombreLimpio(const std::string& maya);
    static std::string nombreTipo(const std::string& t);
    static bool esNumero(const std::string& t) { return t == INT || t == DOUBLE; }
    static bool esReferencia(const std::string& t) { return !t.empty() && (t[0] == 'L' || t[0] == '[' || t == NULO); }
    static bool esArreglo(const std::string& t) { return !t.empty() && t[0] == '['; }
    static int tamano(const std::string& tipo) { return tipo == DOUBLE ? 2 : 1; }
    static std::string error(antlr4::Token* t, const std::string& mensaje);

    /* ---------- clases, campos y metodos ---------- */
    Clase* agregarClase(const std::string& nombreMaya, antlr4::Token* token, Nodo nodo, Errores& errores);
    Clase* clase(const std::string& nombreMaya);
    std::vector<Clase*> clases();
    Clase* claseDe(const std::string& descriptor);

    Campo* nuevoCampo(const std::string& nombreMaya, antlr4::Token* token, Nodo tipoNodo, Nodo inicial);
    Metodo* nuevoMetodo(const std::string& nombreMaya, antlr4::Token* token, Nodo nodo, bool constructor);
    void agregarCampo(Clase* c, Campo* campo, Errores& errores);
    void agregarMetodo(Clase* c, Metodo* m, Errores& errores);

    std::string resolverTipo(Nodo tipo, Errores& errores);
    Campo* campo(Clase* c, const std::string& nombre);
    std::vector<Metodo*> metodos(Clase* c, const std::string& nombre);

    /* ---------- variables locales (por alcances) ---------- */
    void iniciarMetodo(Metodo* m);
    void entrarAlcance();
    void salirAlcance();
    std::optional<Local> declararLocal(const std::string& nombre, const std::string& tipo, antlr4::Token* token,
                                       bool parametro);
    std::optional<Local> buscarLocal(const std::string& nombre);
    std::vector<std::string> tiposLocales(Metodo* m);
    int maxCasillas() const { return maxCasillas_; }

    const std::vector<Fila>& filas() const { return filas_; }

private:
    // std::deque no mueve sus elementos al crecer: los punteros siguen siendo validos
    std::deque<Clase> todasClases;
    std::deque<Campo> todosCampos;
    std::deque<Metodo> todosMetodos;
    std::vector<Clase*> ordenClases;
    std::vector<Fila> filas_;

    // variables locales del metodo que se esta generando
    std::vector<std::vector<Local>> alcances;
    int siguienteCasilla = 0, maxCasillas_ = 0;
    std::string ambitoActual;
};
