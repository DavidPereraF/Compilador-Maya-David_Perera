# ===================================================================
#  COMPILADOR MAYA -> BYTECODE, programado en C++ con ANTLR4
#  Se usa en la terminal de WSL (Ubuntu).
# ===================================================================

# ANTLR4: herramienta (.jar, genera el lexer y el parser en C++) y runtime (libreria de C++)
# Las dos deben ser de la misma version: 4.10
ANTLR_JAR = lib/antlr-4.10-complete.jar
RUNTIME   = /usr/include/antlr4-runtime

CXX      = g++
CXXFLAGS = -std=c++17 -O1 -I$(RUNTIME) -Igenerado -Isrc
LIBS     = -lantlr4-runtime

# Lo que ANTLR genera a partir de Maya.g4
GENERADO = generado/MayaLexer.cpp generado/MayaParser.cpp \
           generado/MayaListener.cpp generado/MayaBaseListener.cpp \
           generado/MayaVisitor.cpp generado/MayaBaseVisitor.cpp

# El compilador maya (escrito a mano)
FUENTES  = src/main.cpp src/TablaSimbolos.cpp src/RecolectorListener.cpp \
           src/GeneradorBytecode.cpp src/Codigo.cpp src/ArchivoClass.cpp

OBJETOS  = $(patsubst %.cpp,obj/%.o,$(notdir $(GENERADO) $(FUENTES)))

# Programa a compilar (se puede cambiar: make ejecutar ARCHIVO=pruebas/Suma.maya)
ARCHIVO ?= HolaMundo.maya
CARPETA  = $(dir $(ARCHIVO))

todo: compilador_maya

# 1. ANTLR convierte la gramatica Maya.g4 en C++ (lexer, parser, listener y visitor)
$(GENERADO) &: Maya.g4
	java -jar $(ANTLR_JAR) -Dlanguage=Cpp -listener -visitor -o generado -Xexact-output-dir Maya.g4

# 2. g++ compila cada .cpp a un .o
obj/%.o: generado/%.cpp $(GENERADO)
	@mkdir -p obj
	$(CXX) $(CXXFLAGS) -c $< -o $@

obj/%.o: src/%.cpp src/*.h $(GENERADO)
	@mkdir -p obj
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 3. Se juntan todos los .o en el ejecutable del compilador maya
compilador_maya: $(OBJETOS)
	$(CXX) -o $@ $(OBJETOS) $(LIBS)

# Se usa el compilador maya:
# 4. codigo .maya -> compilador_maya -> Programa .class (uno por cada Xook)
compilar: compilador_maya
	./compilador_maya $(ARCHIVO)

# 5. Programa .class -> JVM -> CPU   (empieza en la clase que tiene Chuun)
ejecutar: compilar
	java -Dstdout.encoding=UTF-8 -cp $(CARPETA) $$(./compilador_maya -nombre $(ARCHIVO) 2>/dev/null)

tokens: compilador_maya
	./compilador_maya -tokens $(ARCHIVO)

arbol: compilador_maya
	./compilador_maya -arbol $(ARCHIVO)

tabla: compilador_maya
	./compilador_maya -tabla $(ARCHIVO)

bytecode: compilador_maya
	./compilador_maya -bytecode $(ARCHIVO)

# javap es la herramienta de Java que lee un .class y muestra lo que tiene adentro
javap: compilar
	javap -J-Dstdout.encoding=UTF-8 -c -p -cp $(CARPETA) $(CARPETA)*.class

# El .class en hexadecimal
hex: compilar
	for c in $(CARPETA)*.class; do echo "== $$c"; od -A x -t x1z -v $$c; done

# Ejemplos (carpeta ejemplos/)
hola: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/1_HolaMundo/HolaMundo.maya

for: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/2_For/For.maya

suma: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/3_Suma/Suma.maya

ifelse: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/4_IfElse/IfElse.maya

metodos: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/5_Metodos/Metodos.maya

objetos: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/6_Objetos/Objetos.maya

ciclos: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/7_Ciclos/Ciclos.maya

operadores: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/8_Operadores/Operadores.maya

arreglos: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/9_Arreglos/Arreglos.maya

sinmain: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=ejemplos/10_SinMain/Calculadora.maya

basicos: hola for suma ifelse
nuevos: metodos objetos ciclos operadores arreglos sinmain
ejemplos: basicos nuevos

# Pruebas: suma y multiplicacion (carpeta pruebas/)
pruebas: compilador_maya
	@$(MAKE) -s ejecutar ARCHIVO=pruebas/Suma.maya
	@$(MAKE) -s ejecutar ARCHIVO=pruebas/Multiplicacion.maya

# Programas con errores (carpeta errores/): cada uno muestra sus mensajes
errores: compilador_maya
	@for f in errores/*.maya; do echo "######## $$f"; $(MAKE) -s ejecutar ARCHIVO=$$f 2>&1 | grep -v "^make"; echo; done

limpiar:
	rm -rf obj compilador_maya
	rm -f *.class pruebas/*.class ejemplos/*/*.class errores/*.class

# Borra tambien lo que genero ANTLR (se vuelve a generar con make)
limpiar-todo: limpiar
	rm -rf generado

.PHONY: todo compilar ejecutar tokens arbol tabla bytecode javap hex hola for suma ifelse metodos objetos \
        ciclos operadores arreglos sinmain basicos nuevos ejemplos pruebas errores limpiar limpiar-todo
