#pragma once
/*
 * PASADA 2: VISITOR -> GENERADOR DE BYTECODE
 *
 * Hereda de MayaBaseVisitor, la clase que ANTLR genera a partir de Maya.g4
 * (generado/MayaBaseVisitor.h). Cada nodo se "visita" con nodo->accept(visitor) y ANTLR
 * llama al metodo visitXxx() de su regla: visitSi(), visitPara(), visitExpresion()...
 *
 * Al visitar una EXPRESION se genera su bytecode y se regresa su TIPO
 * ("I" = MúulXook, "D" = Xet'Xook, "Z" = Jaajil, "Ljava/lang/String;" = Jok'enjok'...).
 *
 *   MúulXook total = a + b;      ->   iload 1 / iload 2 / iadd / istore 3
 *   Ka'alikil (i < 5) { ... }    ->   inicio: iload / iconst_5 / if_icmpge fin ... goto inicio / fin:
 *
 * De paso revisa los tipos, las variables, los metodos y los alcances (analisis semantico).
 */
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "ArchivoClass.h"
#include "Codigo.h"
#include "MayaBaseVisitor.h"
#include "TablaSimbolos.h"

using Tipo = std::string;
using Listados = std::vector<std::pair<std::string, std::vector<std::string>>>;

class GeneradorBytecode : public MayaBaseVisitor {
public:
    GeneradorBytecode(TablaSimbolos& tabla, Errores& errores) : tabla(tabla), errores(errores) {}

    /* Genera el archivo .class completo de una clase */
    Bytes generarClase(TablaSimbolos::Clase* c, const std::string& archivoFuente);

    const Listados& getListados() const { return listados; }

    /* ---------- VISITOR: ANTLR llama a uno de estos segun la regla del nodo ---------- */
    std::any visitBloque(MayaParser::BloqueContext* ctx) override;
    std::any visitSentencia(MayaParser::SentenciaContext* ctx) override;
    std::any visitDeclaracionLocal(MayaParser::DeclaracionLocalContext* ctx) override;
    std::any visitAsignacion(MayaParser::AsignacionContext* ctx) override;
    std::any visitIncremento(MayaParser::IncrementoContext* ctx) override;
    std::any visitLlamadaSentencia(MayaParser::LlamadaSentenciaContext* ctx) override;
    std::any visitImprimir(MayaParser::ImprimirContext* ctx) override;
    std::any visitSi(MayaParser::SiContext* ctx) override;
    std::any visitPara(MayaParser::ParaContext* ctx) override;
    std::any visitMientras(MayaParser::MientrasContext* ctx) override;
    std::any visitHacerMientras(MayaParser::HacerMientrasContext* ctx) override;
    std::any visitRetorno(MayaParser::RetornoContext* ctx) override;
    std::any visitRomper(MayaParser::RomperContext* ctx) override;
    std::any visitContinuar(MayaParser::ContinuarContext* ctx) override;
    std::any visitSimple(MayaParser::SimpleContext* ctx) override;
    std::any visitExpresion(MayaParser::ExpresionContext* ctx) override;
    std::any visitPrimario(MayaParser::PrimarioContext* ctx) override;
    std::any visitCreacion(MayaParser::CreacionContext* ctx) override;
    std::any visitLiteral(MayaParser::LiteralContext* ctx) override;

private:
    using Etiqueta = Codigo::Etiqueta;
    using Clase = TablaSimbolos::Clase;
    using Campo = TablaSimbolos::Campo;
    using Metodo = TablaSimbolos::Metodo;
    using Local = TablaSimbolos::Local;

    /* Un valor que se genera despues (para x += valor): su tipo y como generarlo */
    struct Valor {
        std::function<Tipo()> tipo;
        std::function<Tipo()> generar;
    };

    TablaSimbolos& tabla;
    Errores& errores;
    Listados listados;

    Clase* clase = nullptr;
    Metodo* metodo = nullptr;
    ArchivoClass* archivo = nullptr;
    Codigo* codigo = nullptr;
    std::vector<std::pair<Etiqueta*, Etiqueta*>> ciclos;   // {fin (Xu'ul), continuar (Máan)}
    int contadorEtiquetas = 0;
    bool ensayo = false;              // true: solo se calcula el tipo, sin generar codigo de verdad
    bool avisoInalcanzable = false;

    void error(antlr4::Token* t, const std::string& mensaje);
    Tipo visitar(Nodo n);

    /* metodos */
    void generarMetodo(Metodo* m);
    void inicializarCampos(bool estaticos);

    /* ayudas para emitir */
    void referencia(int opcode, const std::string& nombre, int indice, const std::string& comentario, int sacar,
                    const Tipo& meter);
    Etiqueta* etiqueta(const std::string& nombre);
    void marcar(Etiqueta* e);
    void numero(int n);
    void valorPorDefecto(const Tipo& tipo);
    void quitar(const Tipo& tipo);
    void cargarLocal(const Local& l);
    void guardarLocal(const Local& l);
    void cargarElemento(const Tipo& elem);
    void guardarElemento(const Tipo& elem);
    void nuevoArreglo(const Tipo& elem);
    void convertir(const Tipo& desde, const Tipo& hacia, antlr4::Token* t, const std::string& donde);
    Tipo tipoDe(Nodo e);
    Tipo resolverTipo(Nodo tipo);

    /* sentencias */
    void bloque(Nodo n);
    void cuerpo(Nodo sentencia);
    void sentencia(Nodo n);
    void declaracionLocal(Nodo n);
    void inicializador(Nodo ini, const Tipo& tipo, antlr4::Token* t);
    void asignacion(Nodo n);
    void incremento(Nodo n);
    antlr4::Token* nombreSimple(Nodo e);
    void asignar(Nodo destino, const std::string& base, const Valor& valor, antlr4::Token* op);
    void asignarCampo(Campo* f, const std::string& base, const Valor& valor, antlr4::Token* op, bool sinObjeto);
    void guardarValor(const Tipo& tipo, const std::string& base, const Valor& valor, antlr4::Token* op,
                      const std::string& donde);
    void aTexto(const Tipo& t);
    void llamadaSentencia(Nodo n);
    void imprimir(Nodo n);
    void si(Nodo n);
    void mientras(Nodo n);
    void hacerMientras(Nodo n);
    void para(Nodo n);
    void retorno(Nodo n);
    void romper(Nodo n);
    void continuar(Nodo n);

    /* condiciones */
    Nodo sinParentesis(Nodo e);
    bool esJaajLiteral(Nodo e);
    void condicion(Nodo e, Etiqueta* destino, bool siVerdadero);
    void comparar(Nodo e, const std::string& op, Etiqueta* destino, bool siVerdadero);
    void saltoComparar(const std::string& op, Etiqueta* destino);
    void saltoCero(const std::string& op, Etiqueta* destino);
    Tipo valorBooleano(Nodo e);

    /* expresiones */
    Tipo expresion(Nodo e);
    Tipo aritmetica(Nodo e, const std::string& op);
    void operacion(const std::string& op, const Tipo& tipo);
    Tipo concatenar(Nodo e);
    void partesDeTexto(Nodo e, std::vector<Nodo>& partes);
    Tipo conversion(Nodo e);
    Tipo ternario(Nodo e);
    Tipo accesoArreglo(Nodo e);
    Clase* claseNombrada(Nodo obj);
    Campo* campoDe(Clase* c, antlr4::Token* nombre, bool debeSerEstatico);
    Tipo accesoCampo(Nodo e);
    Tipo largo(const Tipo& t, antlr4::Token* nombre);

    /* llamadas a metodos */
    std::vector<Nodo> argumentos(Nodo args);
    Metodo* resolver(const std::vector<Metodo*>& candidatos, const std::vector<Nodo>& args, antlr4::Token* t,
                     const std::string& que, const std::string& enClase);
    Metodo* revisarAcceso(Metodo* m, antlr4::Token* t);
    void pasarArgumentos(Metodo* m, const std::vector<Nodo>& args);
    void invocar(Metodo* m, int opcode, int conObjeto);
    Tipo llamadaLocal(Nodo p);
    Tipo llamadaConPunto(Nodo e);

    /* primarios */
    Tipo primario(Nodo p);
    Tipo variable(antlr4::Token* id);
    Tipo creacion(Nodo n);
    Tipo literal(Nodo n);
};
