#pragma once
/*
 * CODIGO (bytecode de un metodo)
 *
 * Guarda las instrucciones de la JVM una por una. La JVM es una maquina de PILA:
 *   iconst_5   mete 5 a la pila          pila: [5]
 *   iconst_3   mete 3 a la pila          pila: [5, 3]
 *   iadd       saca dos, mete la suma    pila: [8]
 *
 * Esta clase lleva la cuenta de QUE TIPO hay en cada lugar de la pila, para:
 *   - calcular max_stack (el tamano maximo de la pila; un Xet'Xook ocupa 2 lugares)
 *   - escribir los "frames" del StackMapTable en cada lugar al que se salta
 *
 * Para los ciclos y los if hay SALTOS (goto, if_icmpge...). Como al escribir un salto
 * todavia no se sabe a donde va, se usa una ETIQUETA y al final se calcula la distancia.
 */
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

using Bytes = std::vector<uint8_t>;

class Codigo {
public:
    /* Codigos de operacion (opcodes) que usa este compilador */
    enum Opcode {
        ACONST_NULL = 0x01, ICONST_M1 = 0x02, DCONST_0 = 0x0E, DCONST_1 = 0x0F,
        BIPUSH = 0x10, SIPUSH = 0x11, LDC_W = 0x13, LDC2_W = 0x14,
        ILOAD = 0x15, DLOAD = 0x18, ALOAD = 0x19, ALOAD_0 = 0x2A,
        IALOAD = 0x2E, DALOAD = 0x31, AALOAD = 0x32, BALOAD = 0x33,
        ISTORE = 0x36, DSTORE = 0x39, ASTORE = 0x3A,
        IASTORE = 0x4F, DASTORE = 0x52, AASTORE = 0x53, BASTORE = 0x54,
        POP = 0x57, POP2 = 0x58, DUP = 0x59, DUP2 = 0x5C,
        IADD = 0x60, DADD = 0x63, ISUB = 0x64, DSUB = 0x67, IMUL = 0x68, DMUL = 0x6B,
        IDIV = 0x6C, DDIV = 0x6F, IREM = 0x70, DREM = 0x73, INEG = 0x74, DNEG = 0x77,
        IINC = 0x84, I2D = 0x87, D2I = 0x8E,
        DCMPL = 0x97, DCMPG = 0x98,
        IFEQ = 0x99, IFNE = 0x9A, IFLT = 0x9B, IFGE = 0x9C, IFGT = 0x9D, IFLE = 0x9E,
        IF_ICMPEQ = 0x9F, IF_ICMPNE = 0xA0, IF_ICMPLT = 0xA1, IF_ICMPGE = 0xA2, IF_ICMPGT = 0xA3, IF_ICMPLE = 0xA4,
        IF_ACMPEQ = 0xA5, IF_ACMPNE = 0xA6, GOTO = 0xA7,
        IRETURN = 0xAC, DRETURN = 0xAF, ARETURN = 0xB0, RETURN = 0xB1,
        GETSTATIC = 0xB2, PUTSTATIC = 0xB3, GETFIELD = 0xB4, PUTFIELD = 0xB5,
        INVOKEVIRTUAL = 0xB6, INVOKESPECIAL = 0xB7, INVOKESTATIC = 0xB8,
        NEW = 0xBB, NEWARRAY = 0xBC, ANEWARRAY = 0xBD, ARRAYLENGTH = 0xBE
    };

    /* Lugar del codigo al que se puede saltar */
    struct Etiqueta {
        std::string nombre;
        int posicion = -1;
        bool tieneSaltos = false;
        bool conPila = false;
        std::vector<std::string> pilaEsperada;     // tipos en la pila cuando se salta aqui
    };

    /* Frame del StackMapTable: tipos de las variables y de la pila en un punto */
    struct Frame {
        std::vector<std::string> locales, pila;
    };

    /* sacar = cuantos valores saca de la pila; meter = tipo del valor que mete ("" si no mete nada) */
    void emitir(int opcode, const std::string& texto, int sacar, const std::string& meter,
                std::initializer_list<int> operandos = {});
    void emitir2(int opcode, const std::string& texto, int valor, int sacar, const std::string& meter);

    void sacar(int n);
    void meter(const std::string& tipo);
    void inicializado(const std::string& marca, const std::string& tipo);
    int posicion() const { return (int) bytes.size(); }

    Etiqueta* nuevaEtiqueta(const std::string& nombre);
    void saltar(int opcode, const std::string& nombre, Etiqueta* destino, int sacar);
    void marcar(Etiqueta* e, const std::vector<std::string>& localesActuales);
    bool esAlcanzable() const { return alcanzable; }

    Bytes getBytes() const;
    int getMaxPila() const { return maxPila; }
    const std::map<int, Frame>& getFrames() const { return frames; }
    std::vector<std::string> getListado() const;

private:
    /* Una linea del listado; los saltos se escriben al final, cuando ya se sabe su destino */
    struct Linea {
        int posicion;
        std::string texto;
        Etiqueta* destino;
    };

    Bytes bytes;
    std::vector<Linea> listado;
    std::vector<std::pair<int, Etiqueta*>> saltos;
    std::deque<Etiqueta> etiquetas;
    std::map<int, Frame> frames;
    std::vector<std::string> pila;
    int maxPila = 0;
    bool alcanzable = true;      // false despues de goto / return: lo siguiente no se ejecuta

    int palabras() const;
};
