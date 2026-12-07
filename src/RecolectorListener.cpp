#include "RecolectorListener.h"

/* ================= EVENTOS DEL LISTENER ================= */

/* Entra a "Xook Nombre { ... }": se anota la clase */
void RecolectorListener::enterClase(MayaParser::ClaseContext* ctx) {
    Nodo n(ctx);
    Nodo nombre = n.hijo("nombreClase");
    claseActual = tabla.agregarClase(nombre.texto(), nombre.inicio(), n, errores);
    claseActual->publica = tieneModificador(n, "PUBLICO");
}

/* Sale de la clase */
void RecolectorListener::exitClase(MayaParser::ClaseContext*) { claseActual = nullptr; }

/* Campos, constructores y metodos se guardan para resolver sus tipos al final */
void RecolectorListener::enterCampo(MayaParser::CampoContext* ctx) { miembros.push_back({claseActual, Nodo(ctx)}); }

void RecolectorListener::enterConstructor(MayaParser::ConstructorContext* ctx) {
    miembros.push_back({claseActual, Nodo(ctx)});
}

void RecolectorListener::enterMetodo(MayaParser::MetodoContext* ctx) { miembros.push_back({claseActual, Nodo(ctx)}); }

/* ================= RESOLVER TIPOS ================= */

void RecolectorListener::resolver() {
    for (auto& [c, n] : miembros) {
        if (n.es("campo")) campo(c, n);
        else metodo(c, n, n.es("constructor"));
    }
}

/* K'aj óol MúulXook edad = 0, altura; */
void RecolectorListener::campo(TablaSimbolos::Clase* c, Nodo n) {
    Nodo tipoNodo = n.hijo("tipo");
    std::string tipo = tabla.resolverTipo(tipoNodo, errores);
    for (Nodo v : n.hijos("variable")) {
        antlr4::Token* id = v.token("ID");
        TablaSimbolos::Campo* f = tabla.nuevoCampo(id->getText(), id, tipoNodo, v.hijo("inicializador"));
        f->tipo = tipo;
        f->estatico = tieneModificador(n, "ESTATICO");
        f->privado = tieneModificador(n, "PRIVADO");
        tabla.agregarCampo(c, f, errores);
    }
}

void RecolectorListener::metodo(TablaSimbolos::Clase* c, Nodo n, bool constructor) {
    Nodo nombreNodo = constructor ? n.hijo("nombreClase") : n.hijo("nombreMetodo");
    antlr4::Token* token = nombreNodo.inicio();

    if (constructor && TablaSimbolos::clave(nombreNodo.texto()) != TablaSimbolos::clave(c->nombreMaya)) {
        errores.push_back(TablaSimbolos::error(token, "'" + nombreNodo.texto()
                                                          + "' no tiene tipo de retorno: si es un constructor "
                                                            "debe llamarse igual que la clase (" + c->nombreMaya + ")"));
        return;
    }

    TablaSimbolos::Metodo* m = tabla.nuevoMetodo(nombreNodo.texto(), token, n, constructor);
    m->estatico = !constructor && tieneModificador(n, "ESTATICO");
    m->privado = tieneModificador(n, "PRIVADO");
    if (!constructor) {
        Nodo retorno = n.hijo("tipoRetorno");
        m->retorno = retorno.tiene("VACIO") ? TablaSimbolos::VOID : tabla.resolverTipo(retorno.hijo("tipo"), errores);
    }

    if (Nodo parametros = n.hijo("parametros"))
        for (Nodo p : parametros.hijos("parametro")) {
            m->parametros.push_back(tabla.resolverTipo(p.hijo("tipo"), errores));
            m->nombresParametros.push_back(p.token("ID")->getText());
            m->tokensParametros.push_back(p.token("ID"));
        }

    // Chuun(Jok'enjok' [] x) es el metodo principal (main): por ahi empieza el programa
    bool nombreChuun = !constructor && nombreNodo.tiene("PRINCIPAL");
    if (nombreChuun && m->parametros.size() == 1 && m->parametros[0] == "[" + TablaSimbolos::STRING) {
        if (!m->estatico) errores.push_back(TablaSimbolos::error(token, "Chuun (main) debe ser Wa'atal (static)"));
        if (m->retorno != TablaSimbolos::VOID)
            errores.push_back(TablaSimbolos::error(token, "Chuun (main) debe ser Jool (void)"));
        m->esPrincipal = true;
        m->nombre = "main";
    }
    tabla.agregarMetodo(c, m, errores);
}

bool RecolectorListener::tieneModificador(Nodo n, const std::string& token) {
    for (Nodo mod : n.hijos("modificador"))
        if (mod.tiene(token)) return true;
    return false;
}
