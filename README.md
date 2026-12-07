# Compilador Maya → Bytecode (C++ con ANTLR4)

Compilador escrito en **C++**. Lee programas escritos en **Maya** (un lenguaje con estructura parecida a Java, con palabras en maya) y genera directamente archivos **`.class`** que ejecuta la JVM.

```
código .maya  ──►  compilador_maya (C++)  ──►  Programa .class  ──►  JVM (java)  ──►  CPU
```

- El compilador está programado en **C++17**.
- El **lexer** y el **parser** los genera **ANTLR4** a partir de la gramática `Maya.g4`.
- No se genera ningún archivo `.java`: el compilador escribe los bytes del `.class` directamente.

---

## Estructura

```
Compilador_Cpp/
├── Maya.g4                     # Gramática: reglas del lexer (MAYÚSCULAS) y del parser (minúsculas)
├── Makefile                    # Comandos: make, make ejecutar, make objetos...
├── lib/
│   └── antlr-4.10-complete.jar # Herramienta de ANTLR (genera el lexer y el parser en C++)
├── src/                        # El compilador maya (escrito a mano)
│   ├── main.cpp                # Programa principal: corre todas las fases y escribe los .class
│   ├── Nodo.h                  # Lee el árbol por nombre de regla: hijo("bloque"), token("ID")
│   ├── TablaSimbolos.h/.cpp    # Clases, campos, métodos, variables y sus casillas
│   ├── RecolectorListener.h/.cpp  # Pasada 1 (LISTENER, hereda de MayaBaseListener)
│   ├── GeneradorBytecode.h/.cpp   # Pasada 2 (VISITOR, hereda de MayaBaseVisitor): tipos + bytecode
│   ├── Codigo.h/.cpp           # Instrucciones de un método, saltos y tamaño de la pila
│   └── ArchivoClass.h/.cpp     # Escribe los bytes del .class (constant pool, métodos, StackMapTable)
├── generado/                   # Lo crea ANTLR con make (no se edita a mano)
│   ├── MayaLexer.h/.cpp        #   lexer
│   ├── MayaParser.h/.cpp       #   parser
│   ├── MayaBaseListener.h      #   clase base del listener
│   └── MayaBaseVisitor.h       #   clase base del visitor
├── HolaMundo.maya              # Hola mundo + for + suma + if/else
├── ejemplos/                   # 10 programas de ejemplo
├── pruebas/                    # Suma.maya y Multiplicacion.maya
└── errores/                    # 10 programas con errores
```

## Fases

```
.maya ─► LEXER ─► tokens ─► PARSER ─► árbol ─► LISTENER ─► tabla de símbolos ─► VISITOR ─► bytecode ─► .class
         MayaLexer          MayaParser         pasada 1                         pasada 2     Codigo      ArchivoClass
         (generado)         (generado)         RecolectorListener               GeneradorBytecode
```

| # | Fase | Archivo | Para verla |
|---|---|---|---|
| 1 | Análisis léxico: texto → tokens | `generado/MayaLexer.cpp` | `make tokens` |
| 2 | Análisis sintáctico: tokens → árbol | `generado/MayaParser.cpp` | `make arbol` |
| 3 | Listener (pasada 1): declaraciones → tabla de símbolos | `src/RecolectorListener.cpp` | `make tabla` |
| 4 | Visitor (pasada 2): análisis semántico + bytecode | `src/GeneradorBytecode.cpp` | `make bytecode` |
| 5 | Archivo `.class` | `src/ArchivoClass.cpp` | `make javap` / `make hex` |
| 6 | Ejecución en la JVM | `java` | `make ejecutar` |

---

## Instalar (una sola vez, en WSL)

```bash
sudo apt update
sudo apt install -y g++ make default-jdk libantlr4-runtime-dev
```

`libantlr4-runtime-dev` es la librería de ANTLR para C++ (versión 4.10 en Ubuntu 24.04). La herramienta que genera el parser debe ser **de la misma versión**:

```bash
cd "/mnt/c/Users/chafi/OneDrive/Documentos/Itch/9 Noveno semestre/Lenguajes y Automatas 2/Compilador_Cpp"
mkdir -p lib
wget -O lib/antlr-4.10-complete.jar https://www.antlr.org/download/antlr-4.10-complete.jar
```

## Usar

```bash
cd "/mnt/c/Users/chafi/OneDrive/Documentos/Itch/9 Noveno semestre/Lenguajes y Automatas 2/Compilador_Cpp"

make                 # ANTLR genera el parser en C++ y g++ construye compilador_maya
make ejecutar        # HolaMundo.maya -> .class -> JVM
make ejemplos        # los 10 ejemplos
make errores         # los 10 programas con errores
make tokens          # tokens del lexer
make arbol           # árbol del parser
make tabla           # tabla de símbolos
make bytecode        # instrucciones generadas
make javap           # ver los .class con javap
make hex             # ver los .class en hexadecimal
make limpiar         # borra compilador_maya, obj/ y los .class
make limpiar-todo    # además borra generado/
```

Cualquier comando acepta otro archivo: `make ejecutar ARCHIVO=ejemplos/6_Objetos/Objetos.maya`.

Sin `make`:

```bash
./compilador_maya ejemplos/2_For/For.maya        # genera ejemplos/2_For/Ciclo.class
java -cp ejemplos/2_For Ciclo                    # lo ejecuta
./compilador_maya -bytecode ejemplos/2_For/For.maya
```

---

## Ejemplos

| Archivo | Comando | Qué enseña |
|---|---|---|
| `ejemplos/1_HolaMundo` | `make hola` | Imprimir un texto |
| `ejemplos/2_For` | `make for` | Ciclo `Tia'al` |
| `ejemplos/3_Suma` | `make suma` | Suma de dos variables |
| `ejemplos/4_IfElse` | `make ifelse` | `Wáa` / `WáaMa'` |
| `ejemplos/5_Metodos` | `make metodos` | Parámetros, `Suut`, recursión, sobrecarga |
| `ejemplos/6_Objetos` | `make objetos` | Clases, constructores, `Lela'`, `Túumben`, privado |
| `ejemplos/7_Ciclos` | `make ciclos` | `Ka'alikil`, `Beet`, `Xu'ul`, `Máan` |
| `ejemplos/8_Operadores` | `make operadores` | Todos los operadores y conversiones |
| `ejemplos/9_Arreglos` | `make arreglos` | Arreglos, `Chowakil`, ordenamiento |
| `ejemplos/10_SinMain` | `make sinmain` | Clase sin `Chuun` usada por otra |

## Qué cambió respecto a la versión en Java (`Compilador_Bytecode`)

| | Versión Java | Esta versión |
|---|---|---|
| Lenguaje del compilador | Java | **C++17** |
| Lexer y parser | ANTLR en modo intérprete (lee `Maya.g4` al compilar) | ANTLR **genera** `MayaLexer.cpp` y `MayaParser.cpp` desde `Maya.g4` |
| Listener | `implements ParseTreeListener` | `: public MayaBaseListener` (`enterClase`, `enterMetodo`…) |
| Visitor | `extends AbstractParseTreeVisitor` | `: public MayaBaseVisitor` (`visitSi`, `visitPara`, `visitExpresion`…) |
| Ejecutable | `java CompiladorMaya` | `./compilador_maya` |
| Resultado | `.class` | `.class` (los mismos bytes de instrucciones) |
| Lenguaje Maya, ejemplos y mensajes de error | — | Iguales |

## Palabras del lenguaje

| Maya | Java | | Maya | Java |
|---|---|---|---|---|
| `K’aj óol` | public | | `Ma' K'aj óol` | private |
| `Xook` | class | | `Xet'Xook` | double |
| `Wa'atal` | static | | `Jaajil` | boolean |
| `Jool` | void | | `Jaaj` / `Tuus` | true / false |
| `Chuun` | main | | `Mixba'al` | null |
| `Jok’enjok’` | String | | `Túumben` | new |
| `MúulXook` | int | | `Lela'` | this |
| `Páak ich` | System.out | | `Ts'íib` | print |
| `E'es` | println | | `Ka'alikil` | while |
| `Tia'al` | for | | `Beet` | do |
| `Wáa` | if | | `Suut` | return |
| `WáaMa'` | else | | `Xu'ul` / `Máan` | break / continue |
| | | | `Chowakil` | length |

**Operadores:** `+ - * / %`, `< > <= >= == !=`, `&& || !`, `= += -= *= /= %=`, `++ --`, `? :`, `(MúulXook) x`.

## VS Code (opcional)

Para que VS Code no marque en rojo los `#include` de ANTLR, en la configuración de C/C++ (`Ctrl+Shift+P` → **C/C++: Edit Configurations (UI)**) agrega en **Include path**:

```
${workspaceFolder}/src
${workspaceFolder}/generado
/usr/include/antlr4-runtime
```

y en **C++ standard** elige `c++17`. Esto funciona si abres la carpeta desde WSL (`code .` en la terminal de Ubuntu).
