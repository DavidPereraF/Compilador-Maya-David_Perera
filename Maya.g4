/*
 * Maya.g4  -  GRAMATICA COMBINADA (LEXER + PARSER EN UN SOLO ARCHIVO)
 *
 * Lenguaje: Java escrito con palabras en maya.
 *   - Reglas del PARSER: empiezan con minuscula (programa, clase, metodo, ...)
 *   - Reglas del LEXER:  empiezan con MAYUSCULA (PUBLICO, ID, NUMERO, ...)
 *
 * ANTLR4 convierte este archivo en C++ (carpeta generado/):
 *   MayaLexer.cpp / MayaParser.cpp          -> el lexer y el parser
 *   MayaBaseListener.h / MayaBaseVisitor.h  -> clases base del listener y del visitor
 * El compilador maya (src/) usa esas clases para leer el programa .maya.
 */
grammar Maya;

/* =========================================================================
 *  PARSER (sintaxis)
 * ========================================================================= */

// Un archivo puede tener una o varias clases. No es obligatorio que tenga Chuun (main).
programa
    : clase+ EOF
    ;

// K'aj óol Xook Nombre { ... }                     ->  public class Nombre { ... }
clase
    : modificador* CLASE nombreClase '{' miembro* '}'
    ;

nombreClase
    : ID
    | PRINCIPAL                 // la clase tambien se puede llamar "Chuun"
    ;

// Lo que puede haber dentro de una clase
miembro
    : constructor
    | metodo
    | campo
    ;

// K'aj óol = public    Ma' K'aj óol = private    Wa'atal = static
modificador
    : PUBLICO
    | PRIVADO
    | ESTATICO
    ;

// Variables de la clase (atributos):  K'aj óol MúulXook edad = 0;
campo
    : modificador* tipo variable (',' variable)* ';'
    ;

variable
    : ID ('=' inicializador)?
    ;

inicializador
    : expresion
    | arregloLiteral
    ;

// {1, 2, 3}
arregloLiteral
    : '{' (inicializador (',' inicializador)*)? '}'
    ;

// Constructor: lleva el nombre de la clase y no tiene tipo de retorno
// K'aj óol Persona(Jok'enjok' n) { ... }          ->  public Persona(String n) { ... }
constructor
    : modificador* nombreClase '(' parametros? ')' bloque
    ;

// K'aj óol Wa'atal MúulXook sumar(MúulXook a, MúulXook b) { ... }
// K'aj óol Wa'atal Jool Chuun(Jok'enjok' [] na'at) { ... }      ->  main
metodo
    : modificador* tipoRetorno nombreMetodo '(' parametros? ')' bloque
    ;

tipoRetorno
    : VACIO
    | tipo
    ;

nombreMetodo
    : ID
    | PRINCIPAL
    ;

parametros
    : parametro (',' parametro)*
    ;

parametro
    : tipo ID
    ;

// MúulXook   Xet'Xook   Jaajil   Jok'enjok'   Persona   MúulXook[]
tipo
    : tipoBase ('[' ']')?
    ;

tipoBase
    : ENTERO
    | DECIMAL
    | LOGICO
    | CADENA
    | ID                        // una clase del programa
    ;

tipoPrimitivo
    : ENTERO
    | DECIMAL
    ;

/* ------------------------------- sentencias ------------------------------ */

bloque
    : '{' sentencia* '}'
    ;

sentencia
    : bloque
    | declaracionLocal ';'
    | asignacion ';'
    | incremento ';'
    | imprimir
    | si
    | para
    | mientras
    | hacerMientras
    | retorno
    | romper
    | continuar
    | llamadaSentencia ';'
    | ';'
    ;

// MúulXook a = 5, b;
declaracionLocal
    : tipo variable (',' variable)*
    ;

// a = 5    a += 2    lela'.x = 3    lista[i] = 7
asignacion
    : expresion op=('=' | '+=' | '-=' | '*=' | '/=' | '%=') expresion
    ;

// i++   i--   ++i   --i
incremento
    : expresion op=('++' | '--')
    | op=('++' | '--') expresion
    ;

// Una llamada a un metodo o un objeto nuevo usado como sentencia:  saludar();
llamadaSentencia
    : expresion
    ;

// Páak ich.E'es(x);   -> System.out.println(x);
// Páak ich.Ts'íib(x); -> System.out.print(x);
imprimir
    : SISTEMA '.' (IMPRIMIR | ESCRIBIR) '(' expresion? ')' ';'
    ;

// Wáa (cond) ... WáaMa' ...                        ->  if (cond) ... else ...
si
    : SI '(' expresion ')' sentencia (SINO sentencia)?
    ;

// Tia'al (MúulXook i = 0; i < 5; i++) ...          ->  for (...)
para
    : PARA '(' inicioPara? ';' expresion? ';' pasoPara? ')' sentencia
    ;

inicioPara
    : declaracionLocal
    | simple (',' simple)*
    ;

pasoPara
    : simple (',' simple)*
    ;

simple
    : asignacion
    | incremento
    | llamadaSentencia
    ;

// Ka'alikil (cond) ...                             ->  while (cond) ...
mientras
    : MIENTRAS '(' expresion ')' sentencia
    ;

// Beet { ... } Ka'alikil (cond);                   ->  do { ... } while (cond);
hacerMientras
    : HACER sentencia MIENTRAS '(' expresion ')' ';'
    ;

// Suut x;                                          ->  return x;
retorno
    : RETORNO expresion? ';'
    ;

// Xu'ul;                                           ->  break;
romper
    : ROMPER ';'
    ;

// Máan;                                            ->  continue;
continuar
    : CONTINUAR ';'
    ;

/* ------------------------------- expresiones ----------------------------- */
// El orden de las alternativas es la PRECEDENCIA: las de arriba se agrupan primero.
// ANTLR acepta la recursion izquierda (expresion op expresion) directamente.

expresion
    : primario
    | expresion '.' nombreMiembro '(' argumentos? ')'           // objeto.metodo(...)
    | expresion '.' nombreMiembro                               // objeto.campo   lista.Chowakil
    | expresion '[' expresion ']'                               // lista[i]
    | op=('-' | '!') expresion                                  // -x   !x
    | '(' tipoPrimitivo ')' expresion                           // (MúulXook) x
    | expresion op=('*' | '/' | '%') expresion
    | expresion op=('+' | '-') expresion
    | expresion op=('<' | '>' | '<=' | '>=') expresion
    | expresion op=('==' | '!=') expresion
    | expresion op='&&' expresion
    | expresion op='||' expresion
    | <assoc=right> expresion '?' expresion ':' expresion       // cond ? a : b
    ;

nombreMiembro
    : ID
    | LARGO
    | PRINCIPAL
    ;

primario
    : '(' expresion ')'
    | literal
    | LELA                                                      // Lela' = this
    | nombreMetodo '(' argumentos? ')'                          // metodo(...) de la misma clase
    | ID
    | creacion
    ;

// Túumben Persona("Ana", 20)     Túumben MúulXook[5]
creacion
    : NUEVO ID '(' argumentos? ')'
    | NUEVO tipoBase '[' expresion ']'
    ;

argumentos
    : expresion (',' expresion)*
    ;

literal
    : NUMERO
    | DECIMAL_LIT
    | TEXTO
    | VERDADERO
    | FALSO
    | NULO
    ;

/* =========================================================================
 *  LEXER (tokens)
 * ========================================================================= */
// Las palabras reservadas van ANTES que ID: si empatan en largo, gana la primera.
// Se aceptan el apostrofo recto ' y el tipografico ’, y las vocales con o sin acento.

PUBLICO   : 'K' APOS 'aj' ESP ('ó' | 'o') 'ol' ;                    // public
PRIVADO   : 'Ma' APOS ESP? 'K' APOS 'aj' ESP ('ó' | 'o') 'ol' ;     // private
CLASE     : 'Xook' ;                                               // class
ESTATICO  : 'Wa' APOS 'atal' ;                                     // static
VACIO     : 'Jool' ;                                               // void
PRINCIPAL : 'Chuun' ;                                              // main
CADENA    : 'Jok' APOS 'enjok' APOS ;                              // String
ENTERO    : 'M' ('ú' | 'u') 'ulXook'                               // int
          | 'Tul' ('á' | 'a') 'akal' ;
DECIMAL   : 'Xet' APOS 'Xook' ;                                    // double
LOGICO    : 'Jaajil' ;                                             // boolean
VERDADERO : 'Jaaj' ;                                               // true
FALSO     : 'Tuus' ;                                               // false
NULO      : 'Mixba' APOS 'al' ;                                    // null
NUEVO     : 'T' ('ú' | 'u') 'umben' ;                              // new
LELA      : 'Lela' APOS ;                                          // this
SISTEMA   : 'P' ('á' | 'a') 'ak' ESP? ('i' | 'I') 'ch' ;           // System.out
IMPRIMIR  : 'E' APOS 'es' ;                                        // println
ESCRIBIR  : 'Ts' APOS ('í' | 'i') 'ib' ;                           // print
PARA      : 'Tia' APOS 'al' ;                                      // for
SINO      : 'W' ('á' | 'a') 'a' ESP? 'Ma' APOS ;                   // else
SI        : 'W' ('á' | 'a') 'a' ;                                  // if
MIENTRAS  : 'Ka' APOS 'alikil' ;                                   // while
HACER     : 'Beet' ;                                               // do
RETORNO   : 'Suut' ;                                               // return
ROMPER    : 'Xu' APOS 'ul' ;                                       // break
CONTINUAR : 'M' ('á' | 'a') 'an' ;                                 // continue
LARGO     : 'Chowakil' ;                                           // length

DECIMAL_LIT : [0-9]+ '.' [0-9]+ ;
NUMERO      : [0-9]+ ;
TEXTO       : COMILLA ( '\\' . | ~["“”\\\r\n] )* COMILLA ;   // "texto"  “texto”  "a\tb \"hola\""
ID          : LETRA (LETRA | [0-9] | APOS)* ;

COMENTARIO        : '//' ~[\r\n]* -> skip ;
COMENTARIO_BLOQUE : '/*' .*? '*/' -> skip ;
ESPACIOS          : [ \t\r\n]+    -> skip ;

fragment APOS    : '\'' | '’' ;                               // ' o ’
fragment COMILLA : '"' | '“' | '”' ;                     // " o “ o ”
fragment ESP     : [ \t]+ ;
fragment LETRA   : [a-zA-Z_À-ÿ] ;                        // incluye á é í ó ú ñ
