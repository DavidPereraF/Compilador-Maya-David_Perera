#include "TablaSimbolos.h"

#include <algorithm>

const std::string TablaSimbolos::INT = "I";
const std::string TablaSimbolos::DOUBLE = "D";
const std::string TablaSimbolos::BOOL = "Z";
const std::string TablaSimbolos::VOID = "V";
const std::string TablaSimbolos::STRING = "Ljava/lang/String;";
const std::string TablaSimbolos::NULO = "null";

static const std::string APOSTROFO_CURVO = "\xE2\x80\x99";   // ’ en UTF-8

/* ================= NOMBRES ================= */

/* Ja’abil y Ja'abil son el mismo nombre (dos tipos de apostrofo) */
std::string TablaSimbolos::clave(const std::string& nombre) {
    std::string r = nombre;
    size_t p;
    while ((p = r.find(APOSTROFO_CURVO)) != std::string::npos) r.replace(p, 3, "'");
    return r;
}

/* Nombre valido para la JVM y para el archivo: sin acentos ni apostrofos (Yóok'ol -> Yookol) */
std::string TablaSimbolos::nombreLimpio(const std::string& maya) {
    // letras de U+00C0 a U+00FF sin su acento
    static const char* base = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string r;
    for (size_t i = 0; i < maya.size(); i++) {
        unsigned char c = maya[i];
        if (c == '\'') continue;
        if (maya.compare(i, 3, APOSTROFO_CURVO) == 0) { i += 2; continue; }
        if ((c == 0xC3) && i + 1 < maya.size()) {                       // letra acentuada (2 bytes)
            unsigned codigo = 0xC0 + ((unsigned char) maya[i + 1] - 0x80);
            r += base[codigo - 0xC0];
            i++;
            continue;
        }
        r += (char) c;
    }
    return r;
}

/* Nombre en maya de un tipo, para los mensajes */
std::string TablaSimbolos::nombreTipo(const std::string& t) {
    if (t.empty()) return "?";
    if (t == INT) return "MúulXook";
    if (t == DOUBLE) return "Xet'Xook";
    if (t == BOOL) return "Jaajil";
    if (t == VOID) return "Jool";
    if (t == STRING) return "Jok'enjok'";
    if (t == NULO) return "Mixba'al";
    if (t[0] == '[') return nombreTipo(t.substr(1)) + "[]";
    if (t[0] == 'L') return t.substr(1, t.size() - 2);
    return t;
}

std::string TablaSimbolos::error(antlr4::Token* t, const std::string& mensaje) {
    return "Error semantico (linea " + std::to_string(t->getLine()) + ", columna "
           + std::to_string(t->getCharPositionInLine() + 1) + "): " + mensaje;
}

/* ================= CLASE Y METODO ================= */

TablaSimbolos::Metodo* TablaSimbolos::Clase::principal() const {
    for (Metodo* m : metodos)
        if (m->esPrincipal) return m;
    return nullptr;
}

std::string TablaSimbolos::Metodo::descriptor() const {
    std::string d = "(";
    for (const std::string& p : parametros) d += p;
    return d + ")" + (constructor ? VOID : retorno);
}

std::string TablaSimbolos::Metodo::firmaMaya() const {
    std::string r = nombreMaya + "(";
    for (size_t i = 0; i < parametros.size(); i++) r += (i ? ", " : "") + nombreTipo(parametros[i]);
    return r + ")";
}

/* ================= CLASES, CAMPOS Y METODOS ================= */

TablaSimbolos::Clase* TablaSimbolos::agregarClase(const std::string& nombreMaya, antlr4::Token* token, Nodo nodo,
                                                  Errores& errores) {
    if (Clase* existe = clase(nombreMaya)) {
        errores.push_back(error(token, "la clase '" + nombreMaya + "' ya existe"));
        return existe;
    }
    todasClases.push_back(Clase());
    Clase* c = &todasClases.back();
    c->nombreMaya = nombreMaya;
    c->nombre = nombreLimpio(nombreMaya);
    c->token = token;
    c->nodo = nodo;
    ordenClases.push_back(c);
    filas_.push_back({"clase", nombreMaya, "Xook", "programa", c->nombre + ".class", token->getLine()});
    return c;
}

TablaSimbolos::Clase* TablaSimbolos::clase(const std::string& nombreMaya) {
    for (Clase* c : ordenClases)
        if (clave(c->nombreMaya) == clave(nombreMaya)) return c;
    return nullptr;
}

std::vector<TablaSimbolos::Clase*> TablaSimbolos::clases() { return ordenClases; }

/* Clase a la que pertenece un descriptor "LPersona;" (o nullptr si no es una clase del programa) */
TablaSimbolos::Clase* TablaSimbolos::claseDe(const std::string& descriptor) {
    if (descriptor.empty() || descriptor[0] != 'L') return nullptr;
    std::string nombre = descriptor.substr(1, descriptor.size() - 2);
    for (Clase* c : ordenClases)
        if (c->nombre == nombre) return c;
    return nullptr;
}

TablaSimbolos::Campo* TablaSimbolos::nuevoCampo(const std::string& nombreMaya, antlr4::Token* token, Nodo tipoNodo,
                                                Nodo inicial) {
    todosCampos.push_back(Campo());
    Campo* f = &todosCampos.back();
    f->nombreMaya = nombreMaya;
    f->nombre = nombreLimpio(nombreMaya);
    f->token = token;
    f->tipoNodo = tipoNodo;
    f->inicial = inicial;
    return f;
}

TablaSimbolos::Metodo* TablaSimbolos::nuevoMetodo(const std::string& nombreMaya, antlr4::Token* token, Nodo nodo,
                                                  bool constructor) {
    todosMetodos.push_back(Metodo());
    Metodo* m = &todosMetodos.back();
    m->nombreMaya = nombreMaya;
    m->token = token;
    m->nodo = nodo;
    m->constructor = constructor;
    m->nombre = constructor ? "<init>" : nombreLimpio(nombreMaya);
    return m;
}

void TablaSimbolos::agregarCampo(Clase* c, Campo* f, Errores& errores) {
    if (campo(c, f->nombreMaya)) {
        errores.push_back(error(f->token, "el campo '" + f->nombreMaya + "' ya existe en la clase " + c->nombreMaya));
        return;
    }
    f->clase = c;
    c->campos.push_back(f);
    filas_.push_back({"campo", f->nombreMaya, nombreTipo(f->tipo), c->nombreMaya,
                      std::string(f->estatico ? "Wa'atal " : "") + (f->privado ? "Ma' K'aj óol" : "K'aj óol"),
                      f->token->getLine()});
}

void TablaSimbolos::agregarMetodo(Clase* c, Metodo* m, Errores& errores) {
    m->clase = c;
    std::vector<Metodo*>& lista = m->constructor ? c->constructores : c->metodos;
    for (Metodo* otro : lista)
        if (clave(otro->nombreMaya) == clave(m->nombreMaya) && otro->parametros == m->parametros) {
            errores.push_back(error(m->token, std::string(m->constructor ? "el constructor " : "el metodo ")
                                              + m->firmaMaya() + " ya existe en la clase " + c->nombreMaya));
            return;
        }
    lista.push_back(m);
    filas_.push_back({m->constructor ? "constructor" : "metodo", m->firmaMaya(),
                      m->constructor ? "-" : nombreTipo(m->retorno), c->nombreMaya,
                      std::string(m->estatico ? "Wa'atal " : "") + (m->privado ? "Ma' K'aj óol" : "K'aj óol")
                          + (m->esPrincipal ? " (main)" : ""),
                      m->token->getLine()});
}

/*
 * Convierte un nodo "tipo" o "tipoBase" de Maya.g4 en descriptor:
 *   MúulXook -> I    Jok'enjok' -> Ljava/lang/String;    Persona -> LPersona;    MúulXook[] -> [I
 */
std::string TablaSimbolos::resolverTipo(Nodo tipo, Errores& errores) {
    Nodo base = tipo.es("tipo") ? tipo.hijo("tipoBase") : tipo;
    std::string d;
    if (base.tiene("ENTERO")) d = INT;
    else if (base.tiene("DECIMAL")) d = DOUBLE;
    else if (base.tiene("LOGICO")) d = BOOL;
    else if (base.tiene("CADENA")) d = STRING;
    else {
        antlr4::Token* id = base.token("ID");
        Clase* c = clase(id->getText());
        if (!c) {
            errores.push_back(error(id, "no existe la clase o el tipo '" + id->getText() + "'"));
            d = "Ljava/lang/Object;";
        } else {
            d = c->descriptor();
        }
    }
    return tipo.es("tipo") && tipo.tiene("'['") ? "[" + d : d;
}

TablaSimbolos::Campo* TablaSimbolos::campo(Clase* c, const std::string& nombre) {
    if (!c) return nullptr;
    for (Campo* f : c->campos)
        if (clave(f->nombreMaya) == clave(nombre)) return f;
    return nullptr;
}

/* Metodos de una clase con ese nombre (para elegir el que coincide con los argumentos) */
std::vector<TablaSimbolos::Metodo*> TablaSimbolos::metodos(Clase* c, const std::string& nombre) {
    std::vector<Metodo*> lista;
    if (c)
        for (Metodo* m : c->metodos)
            if (clave(m->nombreMaya) == clave(nombre)) lista.push_back(m);
    return lista;
}

/* ================= VARIABLES LOCALES (por alcances) ================= */

/* Empieza un metodo: la casilla 0 es "this" (Lela') si el metodo no es Wa'atal */
void TablaSimbolos::iniciarMetodo(Metodo* m) {
    alcances.clear();
    alcances.emplace_back();
    siguienteCasilla = m->estatico ? 0 : 1;
    maxCasillas_ = siguienteCasilla;
    ambitoActual = m->clase->nombreMaya + "." + (m->constructor ? m->clase->nombreMaya : m->nombreMaya);
}

void TablaSimbolos::entrarAlcance() { alcances.emplace_back(); }

/* Al cerrar un bloque { } sus variables dejan de existir y sus casillas se reusan */
void TablaSimbolos::salirAlcance() {
    for (const Local& l : alcances.back()) siguienteCasilla -= tamano(l.tipo);
    alcances.pop_back();
}

/* Regresa la variable nueva, o nada si ya existia en el metodo */
std::optional<TablaSimbolos::Local> TablaSimbolos::declararLocal(const std::string& nombre, const std::string& tipo,
                                                                 antlr4::Token* token, bool parametro) {
    if (buscarLocal(nombre)) return std::nullopt;
    Local l{clave(nombre), tipo, siguienteCasilla};
    siguienteCasilla += tamano(tipo);
    maxCasillas_ = std::max(maxCasillas_, siguienteCasilla);
    alcances.back().push_back(l);
    std::string detalle = "casilla " + std::to_string(l.casilla);
    if (alcances.size() > 1 && !parametro) detalle += ", bloque nivel " + std::to_string(alcances.size() - 1);
    filas_.push_back({parametro ? "parametro" : "variable", nombre, nombreTipo(tipo), ambitoActual, detalle,
                      token->getLine()});
    return l;
}

std::optional<TablaSimbolos::Local> TablaSimbolos::buscarLocal(const std::string& nombre) {
    std::string k = clave(nombre);
    for (auto a = alcances.rbegin(); a != alcances.rend(); ++a)
        for (const Local& l : *a)
            if (l.nombre == k) return l;
    return std::nullopt;
}

/* Tipos de las variables que existen ahora, en orden de casilla (para el StackMapTable) */
std::vector<std::string> TablaSimbolos::tiposLocales(Metodo* m) {
    std::vector<std::string> tipos;
    if (!m->estatico) tipos.push_back(m->clase->descriptor());
    std::vector<Local> todas;
    for (const auto& a : alcances) todas.insert(todas.end(), a.begin(), a.end());
    std::sort(todas.begin(), todas.end(), [](const Local& a, const Local& b) { return a.casilla < b.casilla; });
    for (const Local& l : todas) tipos.push_back(l.tipo);
    return tipos;
}
