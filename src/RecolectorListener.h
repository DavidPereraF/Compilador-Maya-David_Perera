#pragma once
/*
 * PASADA 1: LISTENER
 *
 * Hereda de MayaBaseListener, la clase que ANTLR genera a partir de Maya.g4
 * (generado/MayaBaseListener.h). ANTLR recorre el arbol completo con ParseTreeWalker
 * y llama a enterXxx() cuando ENTRA a una regla y a exitXxx() cuando SALE.
 *
 * Aqui solo se RECOLECTAN las declaraciones para la tabla de simbolos:
 *   - cada clase (Xook)
 *   - sus campos, constructores y metodos con sus tipos
 *
 * Gracias a esta pasada, en la pasada 2 (el visitor que genera el bytecode)
 * se puede usar un metodo o una clase aunque este escrito MAS ABAJO en el archivo.
 */
#include <utility>
#include <vector>

#include "MayaBaseListener.h"
#include "TablaSimbolos.h"

class RecolectorListener : public MayaBaseListener {
public:
    RecolectorListener(TablaSimbolos& tabla, Errores& errores) : tabla(tabla), errores(errores) {}

    /* Eventos del listener: ANTLR los llama al recorrer el arbol */
    void enterClase(MayaParser::ClaseContext* ctx) override;
    void exitClase(MayaParser::ClaseContext* ctx) override;
    void enterCampo(MayaParser::CampoContext* ctx) override;
    void enterConstructor(MayaParser::ConstructorContext* ctx) override;
    void enterMetodo(MayaParser::MetodoContext* ctx) override;

    /* Ya se conocen todas las clases: ahora se pueden resolver los tipos de campos y metodos */
    void resolver();

private:
    TablaSimbolos& tabla;
    Errores& errores;
    TablaSimbolos::Clase* claseActual = nullptr;
    std::vector<std::pair<TablaSimbolos::Clase*, Nodo>> miembros;   // para resolver despues

    void campo(TablaSimbolos::Clase* c, Nodo n);
    void metodo(TablaSimbolos::Clase* c, Nodo n, bool constructor);
    static bool tieneModificador(Nodo n, const std::string& token);
};
