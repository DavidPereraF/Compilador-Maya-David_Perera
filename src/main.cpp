/*
 * COMPILADOR MAYA -> BYTECODE  (programado en C++ con ANTLR4)
 *
 *   codigo .maya  ->  compilador_maya  ->  Programa .class  ->  JVM (java)  ->  CPU
 *
 * Fases:
 *   1. LEXER      texto  -> tokens          (MayaLexer, generado por ANTLR desde Maya.g4)
 *   2. PARSER     tokens -> arbol           (MayaParser, generado por ANTLR desde Maya.g4)
 *   3. LISTENER   (pasada 1) recolecta clases, campos y metodos en la tabla de simbolos
 *   4. VISITOR    (pasada 2) revisa tipos y genera el bytecode de cada metodo
 *   5. .class     se escribe un archivo .class por cada clase (Xook)
 *
 * Uso: ./compilador_maya [-tokens] [-arbol] [-tabla] [-bytecode] archivo.maya
 *   -tokens    muestra los tokens que reconoce el lexer
 *   -arbol     muestra el arbol sintactico que construye el parser
 *   -tabla     muestra la tabla de simbolos (clases, campos, metodos, variables)
 *   -bytecode  muestra las instrucciones de la JVM de cada metodo
 *   -nombre    solo escribe el nombre de la clase que tiene Chuun (lo usa el Makefile)
 */
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "antlr4-runtime.h"
#include "MayaLexer.h"
#include "MayaParser.h"

#include "GeneradorBytecode.h"
#include "Nodo.h"
#include "RecolectorListener.h"
#include "TablaSimbolos.h"

namespace fs = std::filesystem;

/* Los errores de ANTLR vienen en ingles; aqui se traducen al espanol */
class ErroresEnEspanol : public antlr4::BaseErrorListener {
public:
    explicit ErroresEnEspanol(std::string fase) : fase(std::move(fase)) {}
    Errores errores;

    void syntaxError(antlr4::Recognizer*, antlr4::Token*, size_t linea, size_t columna, const std::string& mensaje,
                     std::exception_ptr) override {
        std::string m = mensaje;
        const std::vector<std::pair<std::string, std::string>> traducciones = {
            {"extraneous input '<EOF>'", "no se esperaba '<EOF>'"},   // se acabo el archivo antes de tiempo
            {"token recognition error at:", "caracter no reconocido:"},
            {"mismatched input", "no se esperaba"},
            {"extraneous input", "sobra"},
            {"missing", "falta"},
            {"no viable alternative at input", "no se entiende"},
            {"expecting", "se esperaba"},
            {" at '", " antes de '"},
            {"<EOF>", "fin del archivo"},
        };
        for (const auto& [ingles, espanol] : traducciones) {
            size_t p;
            while ((p = m.find(ingles)) != std::string::npos) m.replace(p, ingles.size(), espanol);
        }
        errores.push_back("Error " + fase + " (linea " + std::to_string(linea) + ", columna "
                          + std::to_string(columna + 1) + "): " + m);
    }

private:
    std::string fase;
};

static void terminar(const Errores& errores) {
    for (const std::string& e : errores) std::cerr << e << "\n";
    std::cerr << errores.size() << (errores.size() == 1 ? " error" : " errores") << ": no se genero el .class\n";
    std::exit(1);
}

/* La tabla de simbolos que se lleno en las dos pasadas */
static void imprimirTabla(const TablaSimbolos& tabla) {
    std::cout << "=== Tabla de simbolos ===\n";
    auto columna = [](const std::string& s, size_t ancho) {
        // ancho en letras (no en bytes): las letras con acento ocupan 2 bytes en UTF-8
        size_t letras = 0;
        for (unsigned char c : s) letras += (c & 0xC0) != 0x80;
        return s + std::string(letras < ancho ? ancho - letras : 1, ' ');
    };
    std::cout << columna("CATEGORIA", 13) << columna("NOMBRE", 29) << columna("TIPO", 15) << columna("AMBITO", 29)
              << columna("DETALLE", 27) << "LINEA\n";
    for (const TablaSimbolos::Fila& f : tabla.filas())
        std::cout << columna(f.categoria, 13) << columna(f.nombre, 29) << columna(f.tipo, 15)
                  << columna(f.ambito, 29) << columna(f.detalle, 27) << f.linea << "\n";
    std::cout << "\n";
}

int main(int argc, char* argv[]) {
    bool verTokens = false, verArbol = false, verBytecode = false, verTabla = false, soloNombre = false;
    std::string archivo;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-tokens") verTokens = true;
        else if (a == "-arbol") verArbol = true;
        else if (a == "-bytecode") verBytecode = true;
        else if (a == "-tabla") verTabla = true;
        else if (a == "-nombre") soloNombre = true;
        else archivo = a;
    }
    if (archivo.empty()) {
        std::cerr << "Uso: ./compilador_maya [-tokens] [-arbol] [-tabla] [-bytecode] archivo.maya\n";
        return 1;
    }
    std::ifstream entrada(archivo, std::ios::binary);
    if (!entrada) {
        std::cerr << "No existe el archivo " << archivo << "\n";
        return 1;
    }
    std::stringstream contenido;
    contenido << entrada.rdbuf();

    /* 1. LEXER: texto -> tokens (reglas en MAYUSCULAS de Maya.g4) */
    antlr4::ANTLRInputStream texto(contenido.str());
    MayaLexer lexer(&texto);
    ErroresEnEspanol erroresLexicos("lexico");
    lexer.removeErrorListeners();
    lexer.addErrorListener(&erroresLexicos);
    antlr4::CommonTokenStream tokens(&lexer);
    tokens.fill();

    if (verTokens) {
        std::cout << "=== Tokens ===\n";
        const antlr4::dfa::Vocabulary& v = lexer.getVocabulary();
        for (antlr4::Token* t : tokens.getTokens()) {
            bool fin = t->getType() == antlr4::Token::EOF;
            std::string nombre = fin ? "FIN" : std::string(v.getSymbolicName(t->getType()));
            if (nombre.empty()) nombre = std::string(v.getDisplayName(t->getType()));     // signos: '{', '+', ...
            if (nombre == "'\\u003F'") nombre = "'?'";       // ANTLR para C++ guarda el ? como \u003F
            std::string relleno(nombre.size() < 12 ? 12 - nombre.size() : 1, ' ');
            std::cout << nombre << relleno << " '" << (fin ? "" : t->getText()) << "'  (linea " << t->getLine()
                      << ", col " << t->getCharPositionInLine() + 1 << ")\n";
        }
        std::cout << "\n";
    }

    /* 2. PARSER: tokens -> arbol (reglas en minusculas de Maya.g4) */
    MayaParser parser(&tokens);
    Nodo::usarParser(parser);
    ErroresEnEspanol erroresSintacticos("sintactico");
    parser.removeErrorListeners();
    parser.addErrorListener(&erroresSintacticos);
    MayaParser::ProgramaContext* raiz = parser.programa();

    Errores errores = erroresLexicos.errores;
    errores.insert(errores.end(), erroresSintacticos.errores.begin(), erroresSintacticos.errores.end());
    if (!errores.empty()) terminar(errores);

    if (verArbol) {
        std::cout << "=== Arbol sintactico ===\n" << raiz->toStringTree(&parser) << "\n\n";
    }

    /* 3. LISTENER (pasada 1): ParseTreeWalker recorre el arbol y llena la tabla de simbolos */
    TablaSimbolos tabla;
    RecolectorListener recolector(tabla, errores);
    antlr4::tree::ParseTreeWalker::DEFAULT.walk(&recolector, raiz);
    recolector.resolver();
    if (!errores.empty()) terminar(errores);

    // Clase por donde empieza el programa: la que tiene Chuun (main)
    TablaSimbolos::Clase* principal = nullptr;
    for (TablaSimbolos::Clase* c : tabla.clases())
        if (c->principal() && !principal) principal = c;

    if (soloNombre) {
        if (!principal) {
            std::cerr << "Ninguna clase tiene el metodo Chuun: no hay nada que ejecutar\n";
            return 1;
        }
        std::cout << principal->nombre << "\n";
        return 0;
    }

    /* 4. VISITOR (pasada 2): genera el bytecode de cada clase */
    std::string nombreFuente = fs::path(archivo).filename().string();
    GeneradorBytecode generador(tabla, errores);
    std::vector<Bytes> archivos;
    for (TablaSimbolos::Clase* c : tabla.clases()) archivos.push_back(generador.generarClase(c, nombreFuente));
    if (!errores.empty()) terminar(errores);

    if (verTabla) imprimirTabla(tabla);

    if (verBytecode) {
        for (const auto& [titulo, lineas] : generador.getListados()) {
            std::cout << "=== " << titulo << " ===\n";
            for (const std::string& l : lineas) std::cout << l << "\n";
            std::cout << "\n";
        }
    }

    /* 5. ESCRIBE UN .class POR CADA CLASE (en la misma carpeta que el .maya) */
    fs::path carpeta = fs::path(archivo).parent_path();
    std::vector<TablaSimbolos::Clase*> clases = tabla.clases();
    for (size_t i = 0; i < clases.size(); i++) {
        fs::path salida = carpeta / (clases[i]->nombre + ".class");
        std::ofstream out(salida, std::ios::binary);
        out.write((const char*) archivos[i].data(), (std::streamsize) archivos[i].size());
        std::cout << "Compilado: " << archivo << " -> " << salida.string() << " (" << archivos[i].size()
                  << " bytes)" << (clases[i] == principal ? "   <- aqui esta Chuun (main)" : "") << "\n";
    }
    if (!principal)
        std::cout << "Aviso: ninguna clase tiene Chuun (main). Las clases se pueden usar desde otro programa,"
                     " pero no se pueden ejecutar solas.\n";
    return 0;
}
