#include "GeneradorBytecode.h"

#include <algorithm>
#include <memory>

using TS = TablaSimbolos;

static const Tipo I = "I", D = "D", Z = "Z", V = "V", STRING = "Ljava/lang/String;", NULO = "null";
static const std::string SB = "java/lang/StringBuilder";

static std::string nombre(const Tipo& tipo) { return TS::nombreTipo(tipo); }

void GeneradorBytecode::error(antlr4::Token* t, const std::string& mensaje) {
    if (ensayo) return;
    std::string e = TS::error(t, mensaje);
    if (std::find(errores.begin(), errores.end(), e) == errores.end()) errores.push_back(e);
}

/* ================= VISITOR ================= */

/* Visita un nodo: ANTLR llama al visitXxx() de su regla, que regresa el tipo (o nada) */
Tipo GeneradorBytecode::visitar(Nodo n) {
    std::any r = n.contexto()->accept(this);
    return r.has_value() && r.type() == typeid(Tipo) ? std::any_cast<Tipo>(r) : Tipo();
}

std::any GeneradorBytecode::visitBloque(MayaParser::BloqueContext* ctx) { bloque(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitSentencia(MayaParser::SentenciaContext* ctx) { sentencia(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitDeclaracionLocal(MayaParser::DeclaracionLocalContext* ctx) { declaracionLocal(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitAsignacion(MayaParser::AsignacionContext* ctx) { asignacion(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitIncremento(MayaParser::IncrementoContext* ctx) { incremento(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitLlamadaSentencia(MayaParser::LlamadaSentenciaContext* ctx) { llamadaSentencia(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitImprimir(MayaParser::ImprimirContext* ctx) { imprimir(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitSi(MayaParser::SiContext* ctx) { si(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitPara(MayaParser::ParaContext* ctx) { para(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitMientras(MayaParser::MientrasContext* ctx) { mientras(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitHacerMientras(MayaParser::HacerMientrasContext* ctx) { hacerMientras(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitRetorno(MayaParser::RetornoContext* ctx) { retorno(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitRomper(MayaParser::RomperContext* ctx) { romper(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitContinuar(MayaParser::ContinuarContext* ctx) { continuar(Nodo(ctx)); return {}; }
std::any GeneradorBytecode::visitSimple(MayaParser::SimpleContext* ctx) { visitar(Nodo(ctx).parteNodo(0)); return {}; }
std::any GeneradorBytecode::visitExpresion(MayaParser::ExpresionContext* ctx) { return expresion(Nodo(ctx)); }
std::any GeneradorBytecode::visitPrimario(MayaParser::PrimarioContext* ctx) { return primario(Nodo(ctx)); }
std::any GeneradorBytecode::visitCreacion(MayaParser::CreacionContext* ctx) { return creacion(Nodo(ctx)); }
std::any GeneradorBytecode::visitLiteral(MayaParser::LiteralContext* ctx) { return literal(Nodo(ctx)); }

/* ================= CLASE ================= */

static int flags(bool privado, bool estatico) { return (privado ? 0x0002 : 0x0001) | (estatico ? 0x0008 : 0); }

Bytes GeneradorBytecode::generarClase(Clase* c, const std::string& archivoFuente) {
    clase = c;
    ArchivoClass archivoReal;
    archivo = &archivoReal;

    for (Campo* f : c->campos) archivo->agregarCampo(flags(f->privado, f->estatico), f->nombre, f->tipo);

    if (c->constructores.empty()) {                     // sin constructor: se crea uno vacio
        Metodo* porDefecto = tabla.nuevoMetodo(c->nombreMaya, c->token, Nodo(), true);
        porDefecto->clase = c;
        generarMetodo(porDefecto);
    }
    for (Metodo* m : c->constructores) generarMetodo(m);
    for (Metodo* m : c->metodos) generarMetodo(m);

    bool hayEstaticos = false;
    for (Campo* f : c->campos)
        if (f->estatico && f->inicial) hayEstaticos = true;
    if (hayEstaticos) {                                 // valores iniciales de los campos Wa'atal
        Metodo* clinit = tabla.nuevoMetodo("<clinit>", c->token, Nodo(), false);
        clinit->nombre = "<clinit>";
        clinit->estatico = true;
        clinit->clase = c;
        generarMetodo(clinit);
    }
    Bytes resultado = archivo->generar(c->publica ? 0x0021 : 0x0020, c->nombre, archivoFuente);
    archivo = nullptr;
    return resultado;
}

/* ================= METODOS ================= */

void GeneradorBytecode::generarMetodo(Metodo* m) {
    metodo = m;
    Codigo codigoReal;
    codigo = &codigoReal;
    contadorEtiquetas = 0;
    ciclos.clear();
    tabla.iniciarMetodo(m);

    for (size_t i = 0; i < m->parametros.size(); i++)
        if (!tabla.declararLocal(m->nombresParametros[i], m->parametros[i], m->tokensParametros[i], true))
            error(m->tokensParametros[i], "el parametro '" + m->nombresParametros[i] + "' esta repetido");

    if (m->nombre == "<clinit>") {
        inicializarCampos(true);                                  // valores iniciales de los campos Wa'atal
    } else if (m->constructor) {
        // super(): todo objeto primero se construye como Object
        codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
        referencia(Codigo::INVOKESPECIAL, "invokespecial", archivo->metodo("java/lang/Object", "<init>", "()V"),
                   "Object.<init>", 1, "");
        inicializarCampos(false);                                 // valores iniciales de los campos
    }
    if (m->nodo) visitar(m->nodo.hijo("bloque"));

    if (codigo->esAlcanzable()) {
        if (m->constructor || m->retorno == V) codigo->emitir(Codigo::RETURN, "return", 0, "");
        else error(m->token, "al metodo " + m->nombreMaya + " le falta Suut (return) al final");
    }

    int f = m->nombre == "<clinit>" ? 0x0008 : flags(m->privado, m->estatico);
    archivo->agregarMetodo(f, m->nombre, m->descriptor(), *codigo, std::max(tabla.maxCasillas(), 1));

    std::string titulo = clase->nombre + "." + m->nombre + m->descriptor()
                         + (m->constructor ? "   (constructor)" : m->esPrincipal ? "   (Chuun = main)" : "");
    listados.push_back({titulo, codigo->getListado()});
    codigo = nullptr;
}

/* Campos con valor inicial: se asignan en el constructor (o en <clinit> si son Wa'atal) */
void GeneradorBytecode::inicializarCampos(bool estaticos) {
    for (Campo* f : clase->campos) {
        if (f->estatico != estaticos || !f->inicial) continue;
        if (!estaticos) codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
        inicializador(f->inicial, f->tipo, f->token);
        int ref = archivo->campo(clase->nombre, f->nombre, f->tipo);
        if (estaticos) referencia(Codigo::PUTSTATIC, "putstatic", ref, clase->nombre + "." + f->nombre, 1, "");
        else referencia(Codigo::PUTFIELD, "putfield", ref, clase->nombre + "." + f->nombre, 2, "");
    }
}

/* ================= AYUDAS PARA EMITIR ================= */

/* Instruccion que usa el constant pool:  getstatic #13  // System.out */
void GeneradorBytecode::referencia(int opcode, const std::string& nombre, int indice, const std::string& comentario,
                                   int sacar, const Tipo& meter) {
    codigo->emitir2(opcode, nombre + " #" + std::to_string(indice) + "  // " + comentario, indice, sacar, meter);
}

Codigo::Etiqueta* GeneradorBytecode::etiqueta(const std::string& nombre) {
    return codigo->nuevaEtiqueta(nombre + "_" + std::to_string(++contadorEtiquetas));
}

void GeneradorBytecode::marcar(Etiqueta* e) { codigo->marcar(e, tabla.tiposLocales(metodo)); }

/* Mete un numero entero a la pila con la instruccion mas corta posible */
void GeneradorBytecode::numero(int n) {
    if (n >= -1 && n <= 5)
        codigo->emitir(Codigo::ICONST_M1 + n + 1, n == -1 ? "iconst_m1" : "iconst_" + std::to_string(n), 0, I);
    else if (n >= -128 && n <= 127)
        codigo->emitir(Codigo::BIPUSH, "bipush " + std::to_string(n), 0, I, {n});
    else if (n >= -32768 && n <= 32767)
        codigo->emitir2(Codigo::SIPUSH, "sipush " + std::to_string(n), n, 0, I);
    else
        referencia(Codigo::LDC_W, "ldc_w", archivo->entero(n), "int " + std::to_string(n), 0, I);
}

void GeneradorBytecode::valorPorDefecto(const Tipo& tipo) {
    if (tipo == D) codigo->emitir(Codigo::DCONST_0, "dconst_0", 0, D);
    else if (tipo == I || tipo == Z) numero(0);
    else codigo->emitir(Codigo::ACONST_NULL, "aconst_null", 0, NULO);
}

void GeneradorBytecode::quitar(const Tipo& tipo) {
    if (tipo.empty() || tipo == V) return;
    if (tipo == D) codigo->emitir(Codigo::POP2, "pop2", 1, "");
    else codigo->emitir(Codigo::POP, "pop", 1, "");
}

void GeneradorBytecode::cargarLocal(const Local& l) {
    int op = l.tipo == D ? Codigo::DLOAD : (l.tipo == I || l.tipo == Z) ? Codigo::ILOAD : Codigo::ALOAD;
    std::string n = op == Codigo::DLOAD ? "dload" : op == Codigo::ILOAD ? "iload" : "aload";
    codigo->emitir(op, n + " " + std::to_string(l.casilla) + "  // " + l.nombre, 0, l.tipo, {l.casilla});
}

void GeneradorBytecode::guardarLocal(const Local& l) {
    int op = l.tipo == D ? Codigo::DSTORE : (l.tipo == I || l.tipo == Z) ? Codigo::ISTORE : Codigo::ASTORE;
    std::string n = op == Codigo::DSTORE ? "dstore" : op == Codigo::ISTORE ? "istore" : "astore";
    codigo->emitir(op, n + " " + std::to_string(l.casilla) + "  // " + l.nombre, 1, "", {l.casilla});
}

void GeneradorBytecode::cargarElemento(const Tipo& elem) {
    if (elem == I) codigo->emitir(Codigo::IALOAD, "iaload", 2, I);
    else if (elem == D) codigo->emitir(Codigo::DALOAD, "daload", 2, D);
    else if (elem == Z) codigo->emitir(Codigo::BALOAD, "baload", 2, Z);
    else codigo->emitir(Codigo::AALOAD, "aaload", 2, elem);
}

void GeneradorBytecode::guardarElemento(const Tipo& elem) {
    if (elem == I) codigo->emitir(Codigo::IASTORE, "iastore", 3, "");
    else if (elem == D) codigo->emitir(Codigo::DASTORE, "dastore", 3, "");
    else if (elem == Z) codigo->emitir(Codigo::BASTORE, "bastore", 3, "");
    else codigo->emitir(Codigo::AASTORE, "aastore", 3, "");
}

/* Túumben MúulXook[n]: el tamano ya esta en la pila */
void GeneradorBytecode::nuevoArreglo(const Tipo& elem) {
    if (elem == I) codigo->emitir(Codigo::NEWARRAY, "newarray int", 1, "[" + I, {10});
    else if (elem == D) codigo->emitir(Codigo::NEWARRAY, "newarray double", 1, "[" + D, {7});
    else if (elem == Z) codigo->emitir(Codigo::NEWARRAY, "newarray boolean", 1, "[" + Z, {4});
    else referencia(Codigo::ANEWARRAY, "anewarray", archivo->clase(ArchivoClass::interno(elem)), nombre(elem), 1,
                    "[" + elem);
}

/*
 * Convierte el valor de arriba de la pila al tipo que se necesita.
 * MúulXook -> Xet'Xook se convierte solo (i2d); lo demas tiene que ser del mismo tipo.
 */
void GeneradorBytecode::convertir(const Tipo& desde, const Tipo& hacia, antlr4::Token* t, const std::string& donde) {
    if (desde.empty() || hacia.empty() || desde == hacia) return;
    if (desde == I && hacia == D) {
        codigo->emitir(Codigo::I2D, "i2d", 1, D);
        return;
    }
    if (desde == NULO && TS::esReferencia(hacia)) {
        codigo->sacar(1);
        codigo->meter(hacia);
        return;
    }
    error(t, "no se puede usar un " + nombre(desde) + " " + donde + " (se espera " + nombre(hacia) + ")");
}

static bool asignable(const Tipo& desde, const Tipo& hacia) {
    return desde == hacia || (desde == I && hacia == D) || (desde == NULO && TS::esReferencia(hacia));
}

/* Calcula el TIPO de una expresion sin generar codigo de verdad (ensayo) */
Tipo GeneradorBytecode::tipoDe(Nodo e) {
    Codigo* codigoReal = codigo;
    ArchivoClass* archivoReal = archivo;
    int contador = contadorEtiquetas;
    bool antes = ensayo;
    Codigo prueba;
    ArchivoClass archivoPrueba;
    codigo = &prueba;
    archivo = &archivoPrueba;
    ensayo = true;
    Tipo t = visitar(e);
    codigo = codigoReal;
    archivo = archivoReal;
    contadorEtiquetas = contador;
    ensayo = antes;
    return t;
}

Tipo GeneradorBytecode::resolverTipo(Nodo tipo) {
    Errores ignorados;
    return tabla.resolverTipo(tipo, ensayo ? ignorados : errores);
}

/* ================= SENTENCIAS ================= */

void GeneradorBytecode::bloque(Nodo n) {
    tabla.entrarAlcance();
    bool antes = avisoInalcanzable;
    avisoInalcanzable = false;
    for (Nodo s : n.hijos("sentencia")) sentencia(s);
    avisoInalcanzable = antes;
    tabla.salirAlcance();
}

/* El cuerpo de un Wáa / Tia'al / Ka'alikil tiene su propio alcance */
void GeneradorBytecode::cuerpo(Nodo s) {
    tabla.entrarAlcance();
    sentencia(s);
    tabla.salirAlcance();
}

void GeneradorBytecode::sentencia(Nodo n) {
    if (n.esToken(0) && n.textoToken(0) == ";") return;          // sentencia vacia
    if (!codigo->esAlcanzable()) {
        if (!avisoInalcanzable)
            error(n.inicio(), "esta instruccion nunca se ejecuta (esta despues de un Suut, Xu'ul o Máan)");
        avisoInalcanzable = true;
        return;
    }
    visitar(n.parteNodo(0));
}

/* MúulXook a = 5, b;  ->  iconst_5 / istore 1 / iconst_0 / istore 2 */
void GeneradorBytecode::declaracionLocal(Nodo n) {
    Tipo tipo = resolverTipo(n.hijo("tipo"));
    for (Nodo v : n.hijos("variable")) {
        antlr4::Token* id = v.token("ID");
        if (Nodo ini = v.hijo("inicializador")) inicializador(ini, tipo, id);
        else valorPorDefecto(tipo);                               // toda variable empieza con un valor

        std::optional<Local> l = tabla.declararLocal(id->getText(), tipo, id, false);
        if (!l) {
            error(id, "la variable '" + id->getText() + "' ya fue declarada");
            quitar(tipo);
            continue;
        }
        guardarLocal(*l);
    }
}

/* Valor inicial: una expresion o {1, 2, 3} */
void GeneradorBytecode::inicializador(Nodo ini, const Tipo& tipo, antlr4::Token* t) {
    Nodo lista = ini.hijo("arregloLiteral");
    if (!lista) {
        convertir(visitar(ini.hijo("expresion")), tipo, t, "para '" + t->getText() + "'");
        return;
    }
    if (!TS::esArreglo(tipo)) {
        error(t, "{ ... } solo sirve para arreglos y '" + t->getText() + "' es " + nombre(tipo));
        valorPorDefecto(tipo);
        return;
    }
    Tipo elem = tipo.substr(1);
    std::vector<Nodo> elementos = lista.hijos("inicializador");
    numero((int) elementos.size());
    nuevoArreglo(elem);
    for (size_t i = 0; i < elementos.size(); i++) {
        codigo->emitir(Codigo::DUP, "dup", 0, tipo);
        numero((int) i);
        inicializador(elementos[i], elem, t);
        guardarElemento(elem);
    }
}

/* a = 5    a += 2    obj.x = 3    lista[i] *= 2 */
void GeneradorBytecode::asignacion(Nodo n) {
    Nodo destino = n.parteNodo(0);
    antlr4::Token* op = n.parteToken(1);
    Nodo valor = n.parteNodo(2);
    std::string base = op->getText() == "=" ? "" : op->getText().substr(0, 1);
    asignar(destino, base, Valor{[=] { return tipoDe(valor); }, [=] { return visitar(valor); }}, op);
}

/* i++  i--  ++i  --i */
void GeneradorBytecode::incremento(Nodo n) {
    bool prefijo = n.esToken(0);
    Nodo destino = n.parteNodo(prefijo ? 1 : 0);
    antlr4::Token* op = n.parteToken(prefijo ? 0 : 1);
    std::string suma = op->getText() == "++" ? "+" : "-";

    // variable local MúulXook: una sola instruccion (iinc)
    antlr4::Token* id = nombreSimple(destino);
    std::optional<Local> l = id ? tabla.buscarLocal(id->getText()) : std::nullopt;
    if (l && l->tipo == I) {
        int cuanto = suma == "+" ? 1 : -1;
        codigo->emitir(Codigo::IINC, "iinc " + std::to_string(l->casilla) + ", " + std::to_string(cuanto) + "  // "
                                         + l->nombre + op->getText(),
                       0, "", {l->casilla, cuanto});
        return;
    }
    asignar(destino, suma, Valor{[] { return I; }, [this] { numero(1); return I; }}, op);
}

/* Si la expresion es solo un nombre (x), regresa su token */
antlr4::Token* GeneradorBytecode::nombreSimple(Nodo e) {
    e = sinParentesis(e);
    if (e.cantidad() == 1 && e.parteNodo(0).es("primario")) {
        Nodo p = e.parteNodo(0);
        if (p.cantidad() == 1 && p.esToken(0) && p.parteToken(0)->getType() == Nodo::tipoToken("ID"))
            return p.parteToken(0);
    }
    return nullptr;
}

/*
 * Asignacion general. base = "" para "=", o "+", "-", "*", "/", "%" para "+=", "-="...
 * Funciona con variables, campos (obj.x, Lela'.x, Clase.x) y elementos de arreglos (a[i]).
 */
void GeneradorBytecode::asignar(Nodo destino, const std::string& base, const Valor& valor, antlr4::Token* op) {
    destino = sinParentesis(destino);
    antlr4::Token* id = nombreSimple(destino);

    // ---- variable local o campo de esta clase ----
    if (id) {
        if (std::optional<Local> l = tabla.buscarLocal(id->getText())) {
            if (!base.empty()) cargarLocal(*l);
            guardarValor(l->tipo, base, valor, op, "en '" + id->getText() + "'");
            guardarLocal(*l);
            return;
        }
        if (Campo* f = tabla.campo(clase, id->getText())) {
            asignarCampo(f, base, valor, op, true);
            return;
        }
        error(id, "la variable '" + id->getText() + "' no esta declarada");
        return;
    }

    // ---- objeto.campo  o  Clase.campo ----
    if (destino.cantidad() == 3 && destino.textoToken(1) == ".") {
        Nodo obj = destino.parteNodo(0);
        antlr4::Token* nombreCampo = destino.parteNodo(2).inicio();
        if (Clase* c = claseNombrada(obj)) {
            if (Campo* f = campoDe(c, nombreCampo, true)) asignarCampo(f, base, valor, op, false);
            return;
        }
        Tipo t = visitar(obj);
        Campo* f = campoDe(tabla.claseDe(t), nombreCampo, false);
        if (!f) {
            if (!tabla.claseDe(t)) error(nombreCampo, "un " + nombre(t) + " no tiene campos que se puedan cambiar");
            return;
        }
        if (f->estatico) {
            quitar(t);
            asignarCampo(f, base, valor, op, false);
            return;
        }
        int ref = archivo->campo(f->clase->nombre, f->nombre, f->tipo);
        if (!base.empty()) {
            codigo->emitir(Codigo::DUP, "dup", 0, t);
            referencia(Codigo::GETFIELD, "getfield", ref, f->clase->nombre + "." + f->nombre, 1, f->tipo);
        }
        guardarValor(f->tipo, base, valor, op, "en '" + f->nombreMaya + "'");
        referencia(Codigo::PUTFIELD, "putfield", ref, f->clase->nombre + "." + f->nombre, 2, "");
        return;
    }

    // ---- arreglo[i] ----
    if (destino.cantidad() == 4 && destino.textoToken(1) == "[") {
        Tipo t = visitar(destino.parteNodo(0));
        if (!TS::esArreglo(t)) {
            error(destino.inicio(), "un " + nombre(t) + " no es un arreglo: no se puede usar [ ]");
            return;
        }
        Tipo elem = t.substr(1);
        convertir(visitar(destino.parteNodo(2)), I, destino.parteNodo(2).inicio(), "como posicion del arreglo");
        if (!base.empty()) {
            codigo->emitir(Codigo::DUP2, "dup2", 0, "");
            codigo->meter(t);
            codigo->meter(I);
            cargarElemento(elem);
        }
        guardarValor(elem, base, valor, op, "en el arreglo");
        guardarElemento(elem);
        return;
    }

    error(destino.inicio(), "a '" + destino.texto() + "' no se le puede asignar un valor");
}

/* Campo de esta clase (sin objeto) o Clase.campo / objeto.campo Wa'atal */
void GeneradorBytecode::asignarCampo(Campo* f, const std::string& base, const Valor& valor, antlr4::Token* op,
                                     bool sinObjeto) {
    int ref = archivo->campo(f->clase->nombre, f->nombre, f->tipo);
    std::string n = f->clase->nombre + "." + f->nombre;
    if (f->estatico) {
        if (!base.empty()) referencia(Codigo::GETSTATIC, "getstatic", ref, n, 0, f->tipo);
        guardarValor(f->tipo, base, valor, op, "en '" + f->nombreMaya + "'");
        referencia(Codigo::PUTSTATIC, "putstatic", ref, n, 1, "");
        return;
    }
    if (sinObjeto && metodo->estatico) {
        error(op, "el campo '" + f->nombreMaya + "' no es Wa'atal: no se puede usar en un metodo Wa'atal sin un objeto");
        return;
    }
    codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
    if (!base.empty()) {
        codigo->emitir(Codigo::DUP, "dup", 0, clase->descriptor());
        referencia(Codigo::GETFIELD, "getfield", ref, n, 1, f->tipo);
    }
    guardarValor(f->tipo, base, valor, op, "en '" + f->nombreMaya + "'");
    referencia(Codigo::PUTFIELD, "putfield", ref, n, 2, "");
}

/*
 * Deja en la pila el valor final que se va a guardar.
 * Si es "x += v", el valor actual de x ya esta en la pila.
 */
void GeneradorBytecode::guardarValor(const Tipo& tipo, const std::string& base, const Valor& valor,
                                     antlr4::Token* op, const std::string& donde) {
    if (base.empty()) {
        convertir(valor.generar(), tipo, op, donde);
        return;
    }
    // texto += algo  ->  String.valueOf(texto).concat(String.valueOf(algo))
    if (tipo == STRING && base == "+") {
        referencia(Codigo::INVOKESTATIC, "invokestatic",
                   archivo->metodo("java/lang/String", "valueOf", "(Ljava/lang/Object;)Ljava/lang/String;"),
                   "String.valueOf", 1, STRING);
        aTexto(valor.generar());
        referencia(Codigo::INVOKEVIRTUAL, "invokevirtual",
                   archivo->metodo("java/lang/String", "concat", "(Ljava/lang/String;)Ljava/lang/String;"),
                   "String.concat", 2, STRING);
        return;
    }
    Tipo tv = valor.tipo();
    if (!TS::esNumero(tipo) || !TS::esNumero(tv)) {
        error(op, "'" + op->getText() + "' solo funciona con numeros (MúulXook o Xet'Xook)");
        valor.generar();
        return;
    }
    Tipo res = (tipo == D || tv == D) ? D : I;
    if (tipo == I && res == D) codigo->emitir(Codigo::I2D, "i2d", 1, D);
    Tipo t = valor.generar();
    if (t == I && res == D) codigo->emitir(Codigo::I2D, "i2d", 1, D);
    operacion(base, res);
    if (tipo == I && res == D) codigo->emitir(Codigo::D2I, "d2i", 1, I);
}

/* Convierte el valor de arriba de la pila en texto (String.valueOf) */
void GeneradorBytecode::aTexto(const Tipo& t) {
    if (t == STRING) return;
    std::string d = t == I ? "(I)" : t == D ? "(D)" : t == Z ? "(Z)" : "(Ljava/lang/Object;)";
    referencia(Codigo::INVOKESTATIC, "invokestatic",
               archivo->metodo("java/lang/String", "valueOf", d + "Ljava/lang/String;"), "String.valueOf", 1, STRING);
}

/* saludar();  Túumben Persona();  obj.metodo(); */
void GeneradorBytecode::llamadaSentencia(Nodo n) {
    Nodo e = sinParentesis(n.parteNodo(0));
    bool esLlamada = e.cantidad() >= 5 && e.textoToken(1) == "." && e.textoToken(3) == "(";
    if (e.cantidad() == 1) {
        Nodo p = e.parteNodo(0);
        esLlamada = (bool) p.hijo("nombreMetodo") || (bool) p.hijo("creacion");
    }
    if (!esLlamada) {
        error(n.inicio(), "'" + n.texto() + "' no es una instruccion completa (falta '=' o llamar un metodo)");
        return;
    }
    quitar(visitar(e));                    // si el metodo regresa algo y no se usa, se quita de la pila
}

/* Páak ich.E'es(x) -> System.out.println(x)      Páak ich.Ts'íib(x) -> System.out.print(x) */
void GeneradorBytecode::imprimir(Nodo n) {
    std::string metodoJava = n.tiene("IMPRIMIR") ? "println" : "print";
    int out = archivo->campo("java/lang/System", "out", "Ljava/io/PrintStream;");
    referencia(Codigo::GETSTATIC, "getstatic", out, "System.out", 0, "Ljava/io/PrintStream;");
    Nodo valor = n.hijo("expresion");
    if (!valor) {
        if (metodoJava == "print") error(n.inicio(), "Ts'íib necesita algo que escribir");
        referencia(Codigo::INVOKEVIRTUAL, "invokevirtual", archivo->metodo("java/io/PrintStream", "println", "()V"),
                   "println()", 1, "");
        return;
    }
    Tipo t = visitar(valor);
    if (t == V) error(valor.inicio(), "ese metodo es Jool (no regresa nada): no hay nada que escribir");
    std::string d = t == I ? "(I)V" : t == D ? "(D)V" : t == Z ? "(Z)V"
                  : t == STRING ? "(Ljava/lang/String;)V" : "(Ljava/lang/Object;)V";
    referencia(Codigo::INVOKEVIRTUAL, "invokevirtual", archivo->metodo("java/io/PrintStream", metodoJava, d),
               metodoJava + d, 2, "");
}

/*
 * Wáa (cond) A WáaMa' B   ->      (cond falsa) salta a sino
 *                                 A
 *                                 goto fin
 *                          sino:  B
 *                          fin:
 */
void GeneradorBytecode::si(Nodo n) {
    Etiqueta* sino = etiqueta("sino");
    Etiqueta* fin = etiqueta("fin_si");
    std::vector<Nodo> partes = n.hijos("sentencia");

    condicion(n.hijo("expresion"), sino, false);
    cuerpo(partes[0]);
    if (n.tiene("SINO")) {
        codigo->saltar(Codigo::GOTO, "goto", fin, 0);
        marcar(sino);
        cuerpo(partes[1]);
        marcar(fin);
    } else {
        marcar(sino);
    }
}

/*
 * Ka'alikil (cond) A     ->   inicio:  (cond falsa) salta a fin
 *                                      A
 *                                      goto inicio
 *                             fin:
 */
void GeneradorBytecode::mientras(Nodo n) {
    Etiqueta* inicio = etiqueta("ciclo");
    Etiqueta* fin = etiqueta("fin_ciclo");
    Nodo cond = n.hijo("expresion");

    marcar(inicio);
    if (!esJaajLiteral(cond)) condicion(cond, fin, false);   // Ka'alikil (Jaaj) = ciclo sin fin
    ciclos.push_back({fin, inicio});
    cuerpo(n.hijo("sentencia"));
    ciclos.pop_back();
    codigo->saltar(Codigo::GOTO, "goto", inicio, 0);
    marcar(fin);
}

/*
 * Beet A Ka'alikil (cond);  ->   inicio:  A
 *                                seguir:  (cond verdadera) salta a inicio
 *                                fin:
 */
void GeneradorBytecode::hacerMientras(Nodo n) {
    Etiqueta* inicio = etiqueta("beet");
    Etiqueta* seguir = etiqueta("condicion");
    Etiqueta* fin = etiqueta("fin_beet");
    Nodo cond = n.hijo("expresion");

    marcar(inicio);
    ciclos.push_back({fin, seguir});
    cuerpo(n.hijo("sentencia"));
    ciclos.pop_back();
    marcar(seguir);
    if (esJaajLiteral(cond)) codigo->saltar(Codigo::GOTO, "goto", inicio, 0);
    else condicion(cond, inicio, true);
    marcar(fin);
}

/*
 * Tia'al (inicio; cond; paso) A   ->         inicio
 *                                    ciclo:  (cond falsa) salta a fin
 *                                            A
 *                                    seguir: paso
 *                                            goto ciclo
 *                                    fin:
 */
void GeneradorBytecode::para(Nodo n) {
    tabla.entrarAlcance();                                  // la variable del ciclo (i) solo existe aqui
    if (Nodo inicio = n.hijo("inicioPara")) {
        if (Nodo decl = inicio.hijo("declaracionLocal")) declaracionLocal(decl);
        else for (Nodo s : inicio.hijos("simple")) visitar(s);
    }

    Etiqueta* ciclo = etiqueta("ciclo");
    Etiqueta* seguir = etiqueta("paso");
    Etiqueta* fin = etiqueta("fin_ciclo");
    Nodo cond = n.hijo("expresion");

    marcar(ciclo);
    if (cond && !esJaajLiteral(cond)) condicion(cond, fin, false);
    ciclos.push_back({fin, seguir});
    cuerpo(n.hijo("sentencia"));
    ciclos.pop_back();
    marcar(seguir);
    if (Nodo paso = n.hijo("pasoPara"))
        for (Nodo s : paso.hijos("simple")) visitar(s);
    codigo->saltar(Codigo::GOTO, "goto", ciclo, 0);

    tabla.salirAlcance();
    marcar(fin);
}

/* Suut x;  ->  ireturn / dreturn / areturn        Suut;  ->  return */
void GeneradorBytecode::retorno(Nodo n) {
    Nodo valor = n.hijo("expresion");
    if (metodo->constructor || metodo->retorno == V) {
        if (valor) error(valor.inicio(), "este metodo es Jool (void): Suut no puede regresar un valor");
        codigo->emitir(Codigo::RETURN, "return", 0, "");
        return;
    }
    if (!valor) {
        error(n.inicio(), "Suut debe regresar un " + nombre(metodo->retorno));
        return;
    }
    convertir(visitar(valor), metodo->retorno, valor.inicio(), "como valor de Suut");
    const Tipo& r = metodo->retorno;
    if (r == D) codigo->emitir(Codigo::DRETURN, "dreturn", 1, "");
    else if (r == I || r == Z) codigo->emitir(Codigo::IRETURN, "ireturn", 1, "");
    else codigo->emitir(Codigo::ARETURN, "areturn", 1, "");
}

/* Xu'ul;  ->  goto fin del ciclo */
void GeneradorBytecode::romper(Nodo n) {
    if (ciclos.empty()) { error(n.inicio(), "Xu'ul (break) solo se puede usar dentro de un ciclo"); return; }
    codigo->saltar(Codigo::GOTO, "goto", ciclos.back().first, 0);
}

/* Máan;  ->  goto a la siguiente vuelta del ciclo */
void GeneradorBytecode::continuar(Nodo n) {
    if (ciclos.empty()) { error(n.inicio(), "Máan (continue) solo se puede usar dentro de un ciclo"); return; }
    codigo->saltar(Codigo::GOTO, "goto", ciclos.back().second, 0);
}

/* ================= CONDICIONES (saltos) ================= */

/* Quita los parentesis de afuera: ((x)) -> x */
Nodo GeneradorBytecode::sinParentesis(Nodo e) {
    while (e.es("expresion") && e.cantidad() == 1) {
        Nodo p = e.parteNodo(0);
        if (p.cantidad() == 3 && p.textoToken(0) == "(") e = p.parteNodo(1);
        else break;
    }
    return e;
}

bool GeneradorBytecode::esJaajLiteral(Nodo e) {
    e = sinParentesis(e);
    return e.cantidad() == 1 && e.parteNodo(0).hijo("literal") && e.parteNodo(0).hijo("literal").tiene("VERDADERO");
}

/* Operador binario de una expresion (a op b), o "" si no es binaria */
static std::string operador(Nodo e) { return e.cantidad() == 3 && e.esToken(1) ? e.textoToken(1) : ""; }

static std::string contrario(const std::string& op) {
    if (op == "<") return ">=";
    if (op == ">=") return "<";
    if (op == ">") return "<=";
    if (op == "<=") return ">";
    if (op == "==") return "!=";
    return "==";
}

/*
 * Genera saltos para una condicion:  salta a "destino" si la condicion vale siVerdadero.
 * && y || se evaluan en corto circuito (si ya se sabe el resultado, no se evalua lo demas).
 */
void GeneradorBytecode::condicion(Nodo e, Etiqueta* destino, bool siVerdadero) {
    e = sinParentesis(e);
    if (e.cantidad() == 2 && e.textoToken(0) == "!") {
        condicion(e.parteNodo(1), destino, !siVerdadero);
        return;
    }
    std::string op = operador(e);
    if (op == "&&" || op == "||") {
        bool y = op == "&&";
        if (y != siVerdadero) {          // && que salta si es falso, o || que salta si es verdadero
            condicion(e.parteNodo(0), destino, siVerdadero);
            condicion(e.parteNodo(2), destino, siVerdadero);
        } else {
            Etiqueta* salir = etiqueta(y ? "fin_y" : "fin_o");
            condicion(e.parteNodo(0), salir, !siVerdadero);
            condicion(e.parteNodo(2), destino, siVerdadero);
            marcar(salir);
        }
        return;
    }
    if (op == "<" || op == ">" || op == "<=" || op == ">=" || op == "==" || op == "!=") {
        comparar(e, op, destino, siVerdadero);
        return;
    }
    Tipo t = visitar(e);
    if (t != Z) error(e.inicio(), "la condicion debe ser Jaajil (Jaaj / Tuus), no " + nombre(t));
    codigo->saltar(siVerdadero ? Codigo::IFNE : Codigo::IFEQ, siVerdadero ? "ifne" : "ifeq", destino, 1);
}

/* a < b, a == b ...  ->  if_icmplt / dcmpg + iflt / Objects.equals / if_acmpeq ... */
void GeneradorBytecode::comparar(Nodo e, const std::string& op, Etiqueta* destino, bool siVerdadero) {
    Nodo a = e.parteNodo(0), b = e.parteNodo(2);
    Tipo ta = tipoDe(a), tb = tipoDe(b);
    std::string salto = siVerdadero ? op : contrario(op);
    bool igualdad = op == "==" || op == "!=";

    if (TS::esNumero(ta) && TS::esNumero(tb)) {
        if (ta == D || tb == D) {
            convertir(visitar(a), D, a.inicio(), "");
            convertir(visitar(b), D, b.inicio(), "");
            bool g = op == "<" || op == "<=";
            codigo->emitir(g ? Codigo::DCMPG : Codigo::DCMPL, g ? "dcmpg" : "dcmpl", 2, I);
            saltoCero(salto, destino);
        } else {
            visitar(a);
            visitar(b);
            saltoComparar(salto, destino);
        }
        return;
    }
    if (igualdad && ta == Z && tb == Z) {
        visitar(a);
        visitar(b);
        saltoComparar(salto, destino);
        return;
    }
    if (igualdad && TS::esReferencia(ta) && TS::esReferencia(tb)) {
        visitar(a);
        visitar(b);
        if (ta == STRING || tb == STRING) {
            // dos textos se comparan por su contenido: Objects.equals(a, b)
            referencia(Codigo::INVOKESTATIC, "invokestatic",
                       archivo->metodo("java/util/Objects", "equals", "(Ljava/lang/Object;Ljava/lang/Object;)Z"),
                       "Objects.equals", 2, Z);
            bool saltaSiIgual = salto == "==";
            codigo->saltar(saltaSiIgual ? Codigo::IFNE : Codigo::IFEQ, saltaSiIgual ? "ifne" : "ifeq", destino, 1);
        } else {
            bool eq = salto == "==";
            codigo->saltar(eq ? Codigo::IF_ACMPEQ : Codigo::IF_ACMPNE, eq ? "if_acmpeq" : "if_acmpne", destino, 2);
        }
        return;
    }
    error(e.parteToken(1), "no se puede comparar un " + nombre(ta) + " con un " + nombre(tb) + " usando " + op);
}

void GeneradorBytecode::saltoComparar(const std::string& op, Etiqueta* destino) {
    if (op == "==") codigo->saltar(Codigo::IF_ICMPEQ, "if_icmpeq", destino, 2);
    else if (op == "!=") codigo->saltar(Codigo::IF_ICMPNE, "if_icmpne", destino, 2);
    else if (op == "<") codigo->saltar(Codigo::IF_ICMPLT, "if_icmplt", destino, 2);
    else if (op == ">=") codigo->saltar(Codigo::IF_ICMPGE, "if_icmpge", destino, 2);
    else if (op == ">") codigo->saltar(Codigo::IF_ICMPGT, "if_icmpgt", destino, 2);
    else codigo->saltar(Codigo::IF_ICMPLE, "if_icmple", destino, 2);
}

void GeneradorBytecode::saltoCero(const std::string& op, Etiqueta* destino) {
    if (op == "==") codigo->saltar(Codigo::IFEQ, "ifeq", destino, 1);
    else if (op == "!=") codigo->saltar(Codigo::IFNE, "ifne", destino, 1);
    else if (op == "<") codigo->saltar(Codigo::IFLT, "iflt", destino, 1);
    else if (op == ">=") codigo->saltar(Codigo::IFGE, "ifge", destino, 1);
    else if (op == ">") codigo->saltar(Codigo::IFGT, "ifgt", destino, 1);
    else codigo->saltar(Codigo::IFLE, "ifle", destino, 1);
}

/* Una condicion usada como VALOR (Jaajil x = a < b):  saltos que dejan 1 (Jaaj) o 0 (Tuus) */
Tipo GeneradorBytecode::valorBooleano(Nodo e) {
    Etiqueta* falso = etiqueta("tuus");
    Etiqueta* fin = etiqueta("fin_jaajil");
    condicion(e, falso, false);
    codigo->emitir(Codigo::ICONST_M1 + 2, "iconst_1  // Jaaj", 0, Z);
    codigo->saltar(Codigo::GOTO, "goto", fin, 0);
    marcar(falso);
    codigo->emitir(Codigo::ICONST_M1 + 1, "iconst_0  // Tuus", 0, Z);
    marcar(fin);
    return Z;
}

/* ================= EXPRESIONES ================= */

Tipo GeneradorBytecode::expresion(Nodo e) {
    int n = e.cantidad();
    if (n == 1) return visitar(e.parteNodo(0));                         // primario

    if (n == 2) {                                                        // -x   !x
        if (e.textoToken(0) == "!") return valorBooleano(e);
        Tipo t = visitar(e.parteNodo(1));
        if (!TS::esNumero(t)) {
            error(e.parteToken(0), "el signo '-' solo funciona con numeros, no con " + nombre(t));
            return I;
        }
        codigo->emitir(t == D ? Codigo::DNEG : Codigo::INEG, t == D ? "dneg" : "ineg", 1, t);
        return t;
    }
    if (e.esToken(0) && e.textoToken(0) == "(") return conversion(e);   // (MúulXook) x

    std::string t1 = e.textoToken(1);
    if (t1 == ".") return n == 3 ? accesoCampo(e) : llamadaConPunto(e);
    if (t1 == "[") return accesoArreglo(e);
    if (t1 == "?") return ternario(e);
    if (t1 == "&&" || t1 == "||" || t1 == "<" || t1 == ">" || t1 == "<=" || t1 == ">=" || t1 == "==" || t1 == "!=")
        return valorBooleano(e);
    if (t1 == "+" && (tipoDe(e.parteNodo(0)) == STRING || tipoDe(e.parteNodo(2)) == STRING)) return concatenar(e);
    return aritmetica(e, t1);
}

/* + - * / %  con MúulXook y Xet'Xook (si uno es Xet'Xook, el resultado es Xet'Xook) */
Tipo GeneradorBytecode::aritmetica(Nodo e, const std::string& op) {
    Nodo a = e.parteNodo(0), b = e.parteNodo(2);
    Tipo ta = tipoDe(a), tb = tipoDe(b);
    if (!TS::esNumero(ta) || !TS::esNumero(tb)) {
        error(e.parteToken(1), "el operador '" + op + "' solo funciona con numeros (MúulXook o Xet'Xook), no con "
                                   + nombre(TS::esNumero(ta) ? tb : ta));
        return I;
    }
    Tipo res = (ta == D || tb == D) ? D : I;
    convertir(visitar(a), res, a.inicio(), "");
    convertir(visitar(b), res, b.inicio(), "");
    std::string divisor = sinParentesis(b).texto();
    if ((op == "/" || op == "%") && res == I && divisor.find_first_not_of('0') == std::string::npos)
        error(e.parteToken(1), "division entre cero");
    operacion(op, res);
    return res;
}

void GeneradorBytecode::operacion(const std::string& op, const Tipo& tipo) {
    bool d = tipo == D;
    if (op == "+") codigo->emitir(d ? Codigo::DADD : Codigo::IADD, d ? "dadd" : "iadd", 2, tipo);
    else if (op == "-") codigo->emitir(d ? Codigo::DSUB : Codigo::ISUB, d ? "dsub" : "isub", 2, tipo);
    else if (op == "*") codigo->emitir(d ? Codigo::DMUL : Codigo::IMUL, d ? "dmul" : "imul", 2, tipo);
    else if (op == "/") codigo->emitir(d ? Codigo::DDIV : Codigo::IDIV, d ? "ddiv" : "idiv", 2, tipo);
    else codigo->emitir(d ? Codigo::DREM : Codigo::IREM, d ? "drem" : "irem", 2, tipo);
}

/*
 * "Total: " + x   ->   new StringBuilder / dup / invokespecial <init>
 *                      ldc_w "Total: " / invokevirtual append(String)
 *                      iload x         / invokevirtual append(int)
 *                      invokevirtual toString
 */
Tipo GeneradorBytecode::concatenar(Nodo e) {
    std::string marca = "U:" + std::to_string(codigo->posicion());
    referencia(Codigo::NEW, "new", archivo->clase(SB), "StringBuilder", 0, marca);
    codigo->emitir(Codigo::DUP, "dup", 0, marca);
    referencia(Codigo::INVOKESPECIAL, "invokespecial", archivo->metodo(SB, "<init>", "()V"), "StringBuilder.<init>", 1,
               "");
    codigo->inicializado(marca, "L" + SB + ";");

    std::vector<Nodo> partes;
    partesDeTexto(e, partes);
    for (Nodo parte : partes) {
        Tipo t = visitar(parte);
        if (t == V) error(parte.inicio(), "ese metodo es Jool (no regresa nada): no se puede unir a un texto");
        std::string d = t == I ? "(I)" : t == D ? "(D)" : t == Z ? "(Z)"
                      : t == STRING ? "(Ljava/lang/String;)" : "(Ljava/lang/Object;)";
        referencia(Codigo::INVOKEVIRTUAL, "invokevirtual", archivo->metodo(SB, "append", d + "L" + SB + ";"),
                   "append" + d, 2, "L" + SB + ";");
    }
    referencia(Codigo::INVOKEVIRTUAL, "invokevirtual", archivo->metodo(SB, "toString", "()Ljava/lang/String;"),
               "toString()", 1, STRING);
    return STRING;
}

/* Como en Java: "a" + 1 + 2 = "a12", pero 1 + 2 + "a" = "3a" */
void GeneradorBytecode::partesDeTexto(Nodo e, std::vector<Nodo>& partes) {
    Nodo s = sinParentesis(e);
    if (operador(s) == "+" && (tipoDe(s.parteNodo(0)) == STRING || tipoDe(s.parteNodo(2)) == STRING)) {
        partesDeTexto(s.parteNodo(0), partes);
        partesDeTexto(s.parteNodo(2), partes);
    } else {
        partes.push_back(e);
    }
}

/* (MúulXook) 3.7 -> 3      (Xet'Xook) 5 -> 5.0 */
Tipo GeneradorBytecode::conversion(Nodo e) {
    Tipo hacia = e.parteNodo(1).tiene("ENTERO") ? I : D;
    Tipo desde = visitar(e.parteNodo(3));
    if (desde == hacia) return hacia;
    if (desde == I) codigo->emitir(Codigo::I2D, "i2d", 1, D);
    else if (desde == D) codigo->emitir(Codigo::D2I, "d2i", 1, I);
    else error(e.inicio(), "no se puede convertir un " + nombre(desde) + " a " + nombre(hacia));
    return hacia;
}

/* cond ? a : b */
Tipo GeneradorBytecode::ternario(Nodo e) {
    Nodo a = e.parteNodo(2), b = e.parteNodo(4);
    Tipo ta = tipoDe(a), tb = tipoDe(b), res;
    if (TS::esNumero(ta) && TS::esNumero(tb)) res = (ta == D || tb == D) ? D : I;
    else if (ta == tb) res = ta;
    else if (ta == NULO && TS::esReferencia(tb)) res = tb;
    else if (tb == NULO && TS::esReferencia(ta)) res = ta;
    else {
        error(e.parteToken(1), "las dos opciones de '? :' deben ser del mismo tipo (" + nombre(ta) + " y "
                                   + nombre(tb) + ")");
        res = ta;
    }
    Etiqueta* sino = etiqueta("sino");
    Etiqueta* fin = etiqueta("fin");
    condicion(e.parteNodo(0), sino, false);
    convertir(visitar(a), res, a.inicio(), "");
    codigo->saltar(Codigo::GOTO, "goto", fin, 0);
    marcar(sino);
    convertir(visitar(b), res, b.inicio(), "");
    marcar(fin);
    return res;
}

/* lista[i] */
Tipo GeneradorBytecode::accesoArreglo(Nodo e) {
    Tipo t = visitar(e.parteNodo(0));
    if (!TS::esArreglo(t)) {
        error(e.parteToken(1), "un " + nombre(t) + " no es un arreglo: no se puede usar [ ]");
        return I;
    }
    convertir(visitar(e.parteNodo(2)), I, e.parteNodo(2).inicio(), "como posicion del arreglo");
    Tipo elem = t.substr(1);
    cargarElemento(elem);
    return elem;
}

/* Si la expresion es solo el nombre de una clase (y no una variable), regresa esa clase */
TablaSimbolos::Clase* GeneradorBytecode::claseNombrada(Nodo obj) {
    antlr4::Token* id = nombreSimple(obj);
    if (!id) {
        Nodo s = sinParentesis(obj);
        if (s.cantidad() == 1 && s.parteNodo(0).cantidad() == 1 && !s.parteNodo(0).hijo("nombreMetodo")
            && s.parteNodo(0).esToken(0) && s.parteNodo(0).parteToken(0)->getType() == Nodo::tipoToken("PRINCIPAL"))
            return tabla.clase("Chuun");                     // una clase llamada Chuun
        return nullptr;
    }
    if (tabla.buscarLocal(id->getText()) || tabla.campo(clase, id->getText())) return nullptr;
    return tabla.clase(id->getText());
}

/* Busca un campo y revisa si se puede usar desde aqui */
TablaSimbolos::Campo* GeneradorBytecode::campoDe(Clase* c, antlr4::Token* nombreCampo, bool debeSerEstatico) {
    if (!c) return nullptr;
    Campo* f = tabla.campo(c, nombreCampo->getText());
    if (!f) {
        error(nombreCampo, "la clase " + c->nombreMaya + " no tiene un campo llamado '" + nombreCampo->getText() + "'");
        return nullptr;
    }
    if (f->privado && f->clase != clase)
        error(nombreCampo, "el campo '" + f->nombreMaya + "' es Ma' K'aj óol (privado) en la clase " + c->nombreMaya);
    if (debeSerEstatico && !f->estatico)
        error(nombreCampo, "el campo '" + f->nombreMaya + "' no es Wa'atal: se necesita un objeto de " + c->nombreMaya);
    return f;
}

/* objeto.campo   Clase.campo   lista.Chowakil   texto.Chowakil */
Tipo GeneradorBytecode::accesoCampo(Nodo e) {
    Nodo obj = e.parteNodo(0);
    Nodo miembro = e.parteNodo(2);
    antlr4::Token* nombreCampo = miembro.inicio();

    if (Clase* c = claseNombrada(obj)) {
        Campo* f = campoDe(c, nombreCampo, true);
        if (!f) return I;
        referencia(Codigo::GETSTATIC, "getstatic", archivo->campo(f->clase->nombre, f->nombre, f->tipo),
                   f->clase->nombre + "." + f->nombre, 0, f->tipo);
        return f->tipo;
    }
    Tipo t = visitar(obj);
    if (miembro.tiene("LARGO")) return largo(t, nombreCampo);

    Campo* f = campoDe(tabla.claseDe(t), nombreCampo, false);
    if (!f) {
        if (!tabla.claseDe(t))
            error(nombreCampo, "un " + nombre(t) + " no tiene el campo '" + nombreCampo->getText() + "'");
        return I;
    }
    int ref = archivo->campo(f->clase->nombre, f->nombre, f->tipo);
    if (f->estatico) {
        quitar(t);
        referencia(Codigo::GETSTATIC, "getstatic", ref, f->clase->nombre + "." + f->nombre, 0, f->tipo);
    } else {
        referencia(Codigo::GETFIELD, "getfield", ref, f->clase->nombre + "." + f->nombre, 1, f->tipo);
    }
    return f->tipo;
}

/* Chowakil = largo de un arreglo o de un texto */
Tipo GeneradorBytecode::largo(const Tipo& t, antlr4::Token* nombreMiembro) {
    if (TS::esArreglo(t)) {
        codigo->emitir(Codigo::ARRAYLENGTH, "arraylength", 1, I);
    } else if (t == STRING) {
        referencia(Codigo::INVOKEVIRTUAL, "invokevirtual", archivo->metodo("java/lang/String", "length", "()I"),
                   "String.length()", 1, I);
    } else {
        error(nombreMiembro, "Chowakil (largo) solo funciona con arreglos y Jok'enjok', no con " + nombre(t));
    }
    return I;
}

/* ================= LLAMADAS A METODOS ================= */

std::vector<Nodo> GeneradorBytecode::argumentos(Nodo args) {
    return args ? args.hijos("expresion") : std::vector<Nodo>();
}

/* Elige el metodo que coincide con los argumentos (puede haber varios con el mismo nombre) */
TablaSimbolos::Metodo* GeneradorBytecode::resolver(const std::vector<Metodo*>& candidatos,
                                                   const std::vector<Nodo>& args, antlr4::Token* t,
                                                   const std::string& que, const std::string& enClase) {
    std::vector<Tipo> tipos;
    for (Nodo a : args) tipos.push_back(tipoDe(a));
    if (candidatos.empty()) {
        error(t, "no existe " + que + " en la clase " + enClase);
        return nullptr;
    }
    for (Metodo* m : candidatos)
        if (m->parametros == tipos) return revisarAcceso(m, t);
    for (Metodo* m : candidatos) {
        if (m->parametros.size() != tipos.size()) continue;
        bool ok = true;
        for (size_t i = 0; i < tipos.size(); i++) ok = ok && asignable(tipos[i], m->parametros[i]);
        if (ok) return revisarAcceso(m, t);
    }
    std::string nombres, opciones;
    for (size_t i = 0; i < tipos.size(); i++) nombres += (i ? ", " : "") + nombre(tipos[i]);
    for (Metodo* m : candidatos) opciones += (opciones.empty() ? "" : " o ") + m->firmaMaya();
    error(t, "los valores (" + nombres + ") no coinciden con " + opciones);
    return nullptr;
}

TablaSimbolos::Metodo* GeneradorBytecode::revisarAcceso(Metodo* m, antlr4::Token* t) {
    if (m->privado && m->clase != clase)
        error(t, std::string(m->constructor ? "el constructor " : "el metodo ") + m->firmaMaya()
                     + " es Ma' K'aj óol (privado)");
    return m;
}

/* Mete los argumentos a la pila, convertidos al tipo de cada parametro */
void GeneradorBytecode::pasarArgumentos(Metodo* m, const std::vector<Nodo>& args) {
    for (size_t i = 0; i < args.size(); i++)
        convertir(visitar(args[i]), m->parametros[i], args[i].inicio(), "como valor " + std::to_string(i + 1));
}

void GeneradorBytecode::invocar(Metodo* m, int opcode, int conObjeto) {
    std::string n = opcode == Codigo::INVOKESTATIC ? "invokestatic" : "invokevirtual";
    referencia(opcode, n, archivo->metodo(m->clase->nombre, m->nombre, m->descriptor()),
               m->clase->nombre + "." + m->nombre + m->descriptor(), (int) m->parametros.size() + conObjeto,
               m->retorno);
}

/* metodo(...)  de la misma clase */
Tipo GeneradorBytecode::llamadaLocal(Nodo p) {
    antlr4::Token* t = p.hijo("nombreMetodo").inicio();
    std::vector<Nodo> args = argumentos(p.hijo("argumentos"));
    Metodo* m = resolver(tabla.metodos(clase, t->getText()), args, t, "el metodo '" + t->getText() + "'",
                         clase->nombreMaya);
    if (!m) return I;
    if (m->estatico) {
        pasarArgumentos(m, args);
        invocar(m, Codigo::INVOKESTATIC, 0);
    } else {
        if (metodo->estatico)
            error(t, "el metodo " + m->firmaMaya() + " no es Wa'atal: desde un metodo Wa'atal se llama con un objeto");
        codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
        pasarArgumentos(m, args);
        invocar(m, Codigo::INVOKEVIRTUAL, 1);
    }
    return m->retorno;
}

/* objeto.metodo(...)   Clase.metodo(...)   texto.Chowakil() */
Tipo GeneradorBytecode::llamadaConPunto(Nodo e) {
    Nodo obj = e.parteNodo(0);
    Nodo miembro = e.parteNodo(2);
    antlr4::Token* t = miembro.inicio();
    std::vector<Nodo> args = argumentos(e.hijo("argumentos"));

    if (Clase* c = claseNombrada(obj)) {                                    // Clase.metodo(...)
        Metodo* m = resolver(tabla.metodos(c, t->getText()), args, t, "el metodo '" + t->getText() + "'",
                             c->nombreMaya);
        if (!m) return I;
        if (!m->estatico)
            error(t, "el metodo " + m->firmaMaya() + " no es Wa'atal: se necesita un objeto de " + c->nombreMaya);
        pasarArgumentos(m, args);
        invocar(m, Codigo::INVOKESTATIC, 0);
        return m->retorno;
    }

    Tipo tipo = visitar(obj);
    if (miembro.tiene("LARGO") && args.empty()) return largo(tipo, t);

    Clase* oc = tabla.claseDe(tipo);
    if (!oc) {
        error(t, "un " + nombre(tipo) + " no tiene el metodo '" + t->getText() + "'");
        return I;
    }
    Metodo* m = resolver(tabla.metodos(oc, t->getText()), args, t, "el metodo '" + t->getText() + "'",
                         oc->nombreMaya);
    if (!m) return I;
    if (m->estatico) {
        quitar(tipo);
        pasarArgumentos(m, args);
        invocar(m, Codigo::INVOKESTATIC, 0);
    } else {
        pasarArgumentos(m, args);
        invocar(m, Codigo::INVOKEVIRTUAL, 1);
    }
    return m->retorno;
}

/* ================= PRIMARIOS ================= */

Tipo GeneradorBytecode::primario(Nodo p) {
    if (p.esToken(0) && p.textoToken(0) == "(") return visitar(p.parteNodo(1));
    if (Nodo lit = p.hijo("literal")) return visitar(lit);
    if (Nodo cre = p.hijo("creacion")) return visitar(cre);
    if (p.hijo("nombreMetodo")) return llamadaLocal(p);
    if (p.tiene("LELA")) {
        if (metodo->estatico) error(p.inicio(), "Lela' (this) no se puede usar en un metodo Wa'atal");
        codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
        return clase->descriptor();
    }
    return variable(p.token("ID"));
}

/* Un nombre: variable local, o campo de esta clase */
Tipo GeneradorBytecode::variable(antlr4::Token* id) {
    if (std::optional<Local> l = tabla.buscarLocal(id->getText())) {
        cargarLocal(*l);
        return l->tipo;
    }
    if (Campo* f = tabla.campo(clase, id->getText())) {
        int ref = archivo->campo(clase->nombre, f->nombre, f->tipo);
        if (f->estatico) {
            referencia(Codigo::GETSTATIC, "getstatic", ref, clase->nombre + "." + f->nombre, 0, f->tipo);
        } else {
            if (metodo->estatico)
                error(id, "el campo '" + f->nombreMaya
                              + "' no es Wa'atal: no se puede usar en un metodo Wa'atal sin un objeto");
            codigo->emitir(Codigo::ALOAD_0, "aload_0  // Lela'", 0, clase->descriptor());
            referencia(Codigo::GETFIELD, "getfield", ref, clase->nombre + "." + f->nombre, 1, f->tipo);
        }
        return f->tipo;
    }
    if (tabla.clase(id->getText()))
        error(id, "'" + id->getText() + "' es una clase: falta .campo o .metodo()");
    else
        error(id, "la variable '" + id->getText() + "' no esta declarada");
    numero(0);
    return I;
}

/* Túumben Persona("Ana")    Túumben MúulXook[10] */
Tipo GeneradorBytecode::creacion(Nodo n) {
    if (n.tiene("'['")) {
        Tipo elem = resolverTipo(n.hijo("tipoBase"));
        convertir(visitar(n.hijo("expresion")), I, n.hijo("expresion").inicio(), "como tamano del arreglo");
        nuevoArreglo(elem);
        return "[" + elem;
    }
    antlr4::Token* id = n.token("ID");
    Clase* c = tabla.clase(id->getText());
    if (!c) {
        error(id, "no existe la clase '" + id->getText() + "'");
        return "Ljava/lang/Object;";
    }
    std::vector<Nodo> args = argumentos(n.hijo("argumentos"));
    Metodo* m = nullptr;
    std::string descriptor = "()V";
    if (!c->constructores.empty()) {
        m = resolver(c->constructores, args, id, "ese constructor", c->nombreMaya);
        if (!m) return c->descriptor();
        descriptor = m->descriptor();
    } else if (!args.empty()) {
        error(id, "la clase " + c->nombreMaya + " no tiene constructor con valores: usa Túumben " + c->nombreMaya
                      + "()");
        return c->descriptor();
    }

    std::string marca = "U:" + std::to_string(codigo->posicion());
    referencia(Codigo::NEW, "new", archivo->clase(c->nombre), c->nombre, 0, marca);
    codigo->emitir(Codigo::DUP, "dup", 0, marca);
    if (m) pasarArgumentos(m, args);
    referencia(Codigo::INVOKESPECIAL, "invokespecial", archivo->metodo(c->nombre, "<init>", descriptor),
               c->nombre + ".<init>" + descriptor, (int) args.size() + 1, "");
    codigo->inicializado(marca, c->descriptor());
    return c->descriptor();
}

/* \n = salto de linea, \t = tabulador, \" = comilla, \\ = diagonal */
static std::string escapes(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c != '\\' || i + 1 == s.size()) { r += c; continue; }
        char x = s[++i];
        r += x == 'n' ? '\n' : x == 't' ? '\t' : x;
    }
    return r;
}

/* Quita las comillas del principio y del final: "..." o “...” (las curvas ocupan 3 bytes en UTF-8) */
static std::string sinComillas(const std::string& s) {
    size_t inicio = s[0] == '"' ? 1 : 3;
    size_t fin = s.back() == '"' ? 1 : 3;
    return s.substr(inicio, s.size() - inicio - fin);
}

/* 42   3.14   "texto"   Jaaj   Tuus   Mixba'al */
Tipo GeneradorBytecode::literal(Nodo n) {
    antlr4::Token* t = n.parteToken(0);
    std::string s = t->getText();
    size_t tipo = t->getType();
    if (tipo == Nodo::tipoToken("NUMERO")) {
        long long v = s.size() > 10 ? (1LL << 40) : std::stoll(s);
        if (v > 2147483647LL) {
            error(t, "el numero " + s + " es demasiado grande para un MúulXook (int)");
            v = 0;
        }
        numero((int) v);
        return I;
    }
    if (tipo == Nodo::tipoToken("DECIMAL_LIT")) {
        double v = std::stod(s);
        if (v == 0.0) codigo->emitir(Codigo::DCONST_0, "dconst_0", 0, D);
        else if (v == 1.0) codigo->emitir(Codigo::DCONST_1, "dconst_1", 0, D);
        else referencia(Codigo::LDC2_W, "ldc2_w", archivo->decimal(v), "double " + s, 0, D);
        return D;
    }
    if (tipo == Nodo::tipoToken("TEXTO")) {
        std::string texto = escapes(sinComillas(s));
        referencia(Codigo::LDC_W, "ldc_w", archivo->cadena(texto), "String " + s, 0, STRING);
        return STRING;
    }
    if (tipo == Nodo::tipoToken("VERDADERO")) {
        codigo->emitir(Codigo::ICONST_M1 + 2, "iconst_1  // Jaaj", 0, Z);
        return Z;
    }
    if (tipo == Nodo::tipoToken("FALSO")) {
        codigo->emitir(Codigo::ICONST_M1 + 1, "iconst_0  // Tuus", 0, Z);
        return Z;
    }
    codigo->emitir(Codigo::ACONST_NULL, "aconst_null  // Mixba'al", 0, NULO);
    return NULO;
}
