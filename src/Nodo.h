#pragma once
/*
 * NODO DEL ARBOL SINTACTICO
 *
 * El parser que genera ANTLR (generado/MayaParser.cpp) arma un arbol de nodos.
 * Esta clase permite preguntarle a cada nodo por sus partes usando los nombres
 * de Maya.g4:   nodo.hijo("bloque"),  nodo.token("ID"),  nodo.regla()...
 */
#include <map>
#include <string>
#include <vector>

#include "antlr4-runtime.h"

class Nodo {
public:
    Nodo(antlr4::ParserRuleContext* ctx = nullptr) : ctx(ctx) {}

    /* Se llama una vez en main: guarda los nombres de las reglas y de los tokens */
    static void usarParser(antlr4::Parser& parser) {
        reglas() = parser.getRuleNames();
        const antlr4::dfa::Vocabulary& v = parser.getVocabulary();
        for (size_t i = 0; i <= v.getMaxTokenType(); i++) {
            std::string simbolico(v.getSymbolicName(i)), literal(v.getLiteralName(i));
            if (!simbolico.empty()) tokens()[simbolico] = i;      // ID, NUMERO...
            if (literal == "'\\u003F'") literal = "'?'";       // ANTLR para C++ guarda el ? como \u003F
            if (!literal.empty()) tokens()[literal] = i;          // '(', '[', '+'...
        }
    }

    /* Tipo de token por nombre, para comparar: tipoToken("NUMERO") */
    static size_t tipoToken(const std::string& nombre) {
        auto it = tokens().find(nombre);
        return it == tokens().end() ? 0 : it->second;
    }

    /* Un Nodo vacio es como "null" en Java: if (nodo) ... */
    explicit operator bool() const { return ctx != nullptr; }

    antlr4::ParserRuleContext* contexto() const { return ctx; }

    /* Nombre de la regla de Maya.g4 que formo este nodo: "para", "si", "expresion"... */
    std::string regla() const { return reglas()[ctx->getRuleIndex()]; }

    bool es(const std::string& r) const { return ctx && regla() == r; }

    /* Primer hijo que sea de la regla indicada (o un Nodo vacio) */
    Nodo hijo(const std::string& r) const {
        std::vector<Nodo> lista = hijos(r);
        return lista.empty() ? Nodo() : lista[0];
    }

    /* Todos los hijos de la regla indicada */
    std::vector<Nodo> hijos(const std::string& r) const {
        std::vector<Nodo> lista;
        for (antlr4::tree::ParseTree* h : ctx->children) {
            auto* regla = dynamic_cast<antlr4::ParserRuleContext*>(h);
            if (regla && Nodo(regla).regla() == r) lista.push_back(Nodo(regla));
        }
        return lista;
    }

    /* Primer token de ese tipo: "ID", "SINO", "'('"... (o nullptr) */
    antlr4::Token* token(const std::string& nombre) const {
        size_t tipo = tipoToken(nombre);
        for (antlr4::tree::ParseTree* h : ctx->children) {
            auto* hoja = dynamic_cast<antlr4::tree::TerminalNode*>(h);
            if (hoja && hoja->getSymbol()->getType() == tipo) return hoja->getSymbol();
        }
        return nullptr;
    }

    bool tiene(const std::string& nombreToken) const { return token(nombreToken) != nullptr; }

    /* Partes del nodo en orden (pueden ser tokens o reglas) */
    int cantidad() const { return (int) ctx->children.size(); }

    bool esToken(int i) const {
        return i < cantidad() && dynamic_cast<antlr4::tree::TerminalNode*>(ctx->children[i]) != nullptr;
    }

    Nodo parteNodo(int i) const { return Nodo(dynamic_cast<antlr4::ParserRuleContext*>(ctx->children[i])); }

    antlr4::Token* parteToken(int i) const {
        return dynamic_cast<antlr4::tree::TerminalNode*>(ctx->children[i])->getSymbol();
    }

    /* Texto de la parte i si es token ("" si no lo es) */
    std::string textoToken(int i) const { return esToken(i) ? parteToken(i)->getText() : ""; }

    std::string texto() const { return ctx->getText(); }

    antlr4::Token* inicio() const { return ctx->getStart(); }

private:
    antlr4::ParserRuleContext* ctx;

    static std::vector<std::string>& reglas() { static std::vector<std::string> r; return r; }
    static std::map<std::string, size_t>& tokens() { static std::map<std::string, size_t> t; return t; }
};
