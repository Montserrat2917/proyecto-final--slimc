/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Bison implementation for Yacc-like parsers in C

   Copyright (C) 1984, 1989-1990, 2000-2015, 2018-2021 Free Software Foundation,
   Inc.

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

/* As a special exception, you may create a larger work that contains
   part or all of the Bison parser skeleton and distribute that work
   under terms of your choice, so long as that work isn't itself a
   parser generator using the skeleton or a modified version thereof
   as a parser skeleton.  Alternatively, if you modify or redistribute
   the parser skeleton itself, you may (at your option) remove this
   special exception, which will cause the skeleton and the resulting
   Bison output files to be licensed under the GNU General Public
   License without this special exception.

   This special exception was added by the Free Software Foundation in
   version 2.2 of Bison.  */

/* C LALR(1) parser skeleton written by Richard Stallman, by
   simplifying the original so-called "semantic" parser.  */

/* DO NOT RELY ON FEATURES THAT ARE NOT DOCUMENTED in the manual,
   especially those whose name start with YY_ or yy_.  They are
   private implementation details that can be changed or removed.  */

/* All symbols defined below should begin with yy or YY, to avoid
   infringing on user name space.  This should be done even for local
   variables, as they might otherwise be expanded by user macros.
   There are some unavoidable exceptions within include files to
   define necessary library symbols; they are noted "INFRINGES ON
   USER NAME SPACE" below.  */

/* Identify Bison output, and Bison version.  */
#define YYBISON 30802

/* Bison version string.  */
#define YYBISON_VERSION "3.8.2"

/* Skeleton name.  */
#define YYSKELETON_NAME "yacc.c"

/* Pure parsers.  */
#define YYPURE 0

/* Push parsers.  */
#define YYPUSH 0

/* Pull parsers.  */
#define YYPULL 1




/* First part of user prologue.  */
#line 14 "parser.y"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tabla_simbolos.h"

int  yylex(void);
void yyerror(const char *msg);
extern FILE *yyin;

/* ---------------- Estado semántico global ---------------- */
static const char *cond_ctx = NULL;      /* "if" / "while" mientras se analiza una condición */
static Tipo        cur_ret  = T_VOID;    /* tipo de retorno de la función actual             */
static char        cur_func[MAX_NOMBRE] = "";
static int         hay_main = 0;
static int         contador_bloques = 0;

/* Tras un error sintáctico dentro de una función, la declaración de una variable
 * pudo haberse descartado durante la recuperación. Para no generar errores
 * "no declarada" falsos en cascada, se suprimen hasta el final de esa función. */
static int         sintaxis_rota = 0;

/* Parámetros pendientes de la función que se está declarando */
static char *p_nombre[MAX_PARAMS];
static Tipo  p_tipo[MAX_PARAMS];
static int   p_linea[MAX_PARAMS];
static int   p_count = 0;

/* ---------------- Utilidades de tipos ---------------- */
static int numerico(Tipo t) { return t == T_INT || t == T_DOUBLE; }

/* ¿Se puede asignar un valor de tipo 'origen' a algo de tipo 'destino'?
 *   int    <- int
 *   double <- int, double
 * (double -> int NO es compatible).  T_ERR nunca genera errores nuevos. */
static int compatible(Tipo destino, Tipo origen) {
    if (origen == T_ERR || destino == T_ERR) return 1;
    if (destino == T_DOUBLE) return numerico(origen);
    if (destino == T_INT)    return origen == T_INT;
    return 0;
}

static Tipo tipo_aritmetico(Tipo a, Tipo b, int linea, const char *op) {
    if (a == T_ERR || b == T_ERR) return T_ERR;
    if (!numerico(a) || !numerico(b)) {
        error_sem(linea, "operandos no numéricos para el operador '%s'.", op);
        return T_ERR;
    }
    return (a == T_DOUBLE || b == T_DOUBLE) ? T_DOUBLE : T_INT;
}

/* Operadores relacionales y lógicos: operandos numéricos, resultado int (0/1) */
static Tipo tipo_booleano(Tipo a, Tipo b, int linea, const char *op) {
    if (a == T_ERR || b == T_ERR) return T_ERR;
    if (!numerico(a) || !numerico(b)) {
        error_sem(linea, "operandos no numéricos para el operador '%s'.", op);
        return T_ERR;
    }
    return T_INT;
}

/* ---------------- Variables, asignaciones y declaraciones ---------------- */
static Tipo tipo_variable(const char *nombre, int linea) {
    Simbolo *s = ts_lookup(nombre);
    if (!s) {
        if (sintaxis_rota) return T_ERR;
        if (cond_ctx)
            error_sem(linea, "variable '%s' no declarada en condición '%s'.", nombre, cond_ctx);
        else
            error_sem(linea, "variable '%s' no declarada en el ámbito actual.", nombre);
        return T_ERR;
    }
    if (s->clase == C_FUNC) {
        error_sem(linea, "'%s' es una función y no puede usarse como variable.", nombre);
        return T_ERR;
    }
    return s->tipo;
}

static void asignar(const char *nombre, Tipo t, int linea) {
    Simbolo *s = ts_lookup(nombre);
    if (!s) {
        if (!sintaxis_rota)
            error_sem(linea, "variable '%s' no declarada en el ámbito actual.", nombre);
        return;
    }
    if (s->es_const) {
        error_sem(linea, "no se puede asignar un valor a la constante '%s'.", nombre);
        return;
    }
    if (s->clase == C_FUNC) {
        error_sem(linea, "'%s' es una función y no puede recibir una asignación.", nombre);
        return;
    }
    if (!compatible(s->tipo, t))
        error_sem(linea, "tipo incompatible en la asignación a '%s' (se esperaba '%s', se recibió '%s').",
                  nombre, tipo_str(s->tipo), tipo_str(t));
}

/* Declara una variable / constante local o global.
 * 'tipo_init' = T_ERR significa "sin inicializador" (no se valida). */
static void declarar(const char *nombre, Clase clase, Tipo tipo, int linea, Tipo tipo_init) {
    Simbolo *previo;
    if (!compatible(tipo, tipo_init))
        error_sem(linea, "tipo incompatible en la inicialización de '%s' (se esperaba '%s', se recibió '%s').",
                  nombre, tipo_str(tipo), tipo_str(tipo_init));
    previo = ts_lookup_current(nombre);
    if (previo) {
        error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
        return;
    }
    ts_insert(nombre, clase, tipo, linea);
}

static void declarar_macro(const char *nombre, Tipo tipo, int linea) {
    Simbolo *previo = ts_lookup_current(nombre);
    if (previo) {
        if (previo->clase == C_MACRO)
            error_sem(linea, "macro '%s' ya definida.", nombre);
        else
            error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
        return;
    }
    ts_insert(nombre, C_MACRO, tipo, linea);
}

static void incluir_libreria(const char *lib, int linea) {
    /* Al incluir <stdio.h> queda disponible printf (variádica) */
    if (strcmp(lib, "<stdio.h>") == 0 && !ts_lookup_current("printf")) {
        Simbolo *p = ts_insert("printf", C_FUNC, T_INT, linea);
        p->aridad = -1;
    }
}

/* ---------------- Funciones ---------------- */
static void agregar_param(Tipo t, char *nombre, int linea) {
    if (p_count < MAX_PARAMS) {
        p_nombre[p_count] = nombre;
        p_tipo[p_count]   = t;
        p_linea[p_count]  = linea;
        p_count++;
    } else {
        error_sem(linea, "demasiados parámetros (máximo %d).", MAX_PARAMS);
        free(nombre);
    }
}

/* Se invoca justo después de leer el encabezado: registra la función en el
 * ámbito global, abre su ámbito propio y declara los parámetros en él. */
static void iniciar_funcion(Tipo ret, const char *nombre, int linea) {
    Simbolo *previo = ts_lookup_current(nombre);
    int i;
    sintaxis_rota = 0;
    if (previo) {
        error_sem(linea, "'%s' ya está declarado en este ámbito (línea %d).", nombre, previo->linea);
    } else {
        Simbolo *f = ts_insert(nombre, C_FUNC, ret, linea);
        f->aridad = p_count;
        for (i = 0; i < p_count; i++) f->params[i] = p_tipo[i];
    }
    if (strcmp(nombre, "main") == 0) hay_main = 1;

    cur_ret = ret;
    strncpy(cur_func, nombre, MAX_NOMBRE - 1);
    cur_func[MAX_NOMBRE - 1] = '\0';
    contador_bloques = 0;

    ts_push_scope(nombre);
    for (i = 0; i < p_count; i++) {
        if (ts_lookup_current(p_nombre[i]))
            error_sem(p_linea[i], "parámetro '%s' duplicado en la función '%s'.", p_nombre[i], nombre);
        else
            ts_insert(p_nombre[i], C_PARAM, p_tipo[i], p_linea[i]);
        free(p_nombre[i]);
    }
    p_count = 0;
}

static void abrir_bloque(void) {
    char buf[2 * MAX_NOMBRE];
    snprintf(buf, sizeof buf, "%s:bloque%d", cur_func, ++contador_bloques);
    ts_push_scope(buf);
}

/* ---------------- Llamadas ---------------- */
static Tipo verificar_llamada(const char *nombre, ArgList *args, int linea) {
    Simbolo *s = ts_lookup(nombre);
    int i;
    if (!s) {
        if (!sintaxis_rota) error_sem(linea, "función '%s' no declarada.", nombre);
        return T_ERR;
    }
    if (s->clase != C_FUNC) {
        error_sem(linea, "'%s' no es una función.", nombre);
        return T_ERR;
    }
    if (s->aridad < 0) return s->tipo;               /* printf: sin validación */

    if (args->n != s->aridad) {
        error_sem(linea, "la función '%s' espera %d argumento(s), pero recibió %d.",
                  nombre, s->aridad, args->n);
        return s->tipo;
    }
    for (i = 0; i < args->n && i < MAX_ARGS; i++) {
        if (!compatible(s->params[i], args->tipos[i]))
            error_sem(linea, "tipo incompatible en argumento %d de '%s' (se esperaba '%s', se recibió '%s').",
                      i + 1, nombre, tipo_str(s->params[i]), tipo_str(args->tipos[i]));
    }
    return s->tipo;
}

/* ---------------- Condiciones y return ---------------- */
static void fin_condicion(Tipo t, const char *kw, int linea) {
    cond_ctx = NULL;
    if (t != T_ERR && !numerico(t))
        error_sem(linea, "la condición de '%s' debe ser de tipo numérico (int o double).", kw);
}

static void verificar_return(Tipo t, int linea) {
    if (!compatible(cur_ret, t))
        error_sem(linea, "tipo de retorno incompatible en la función '%s' (se esperaba '%s', se recibió '%s').",
                  cur_func, tipo_str(cur_ret), tipo_str(t));
}

#line 296 "parser.tab.c"

# ifndef YY_CAST
#  ifdef __cplusplus
#   define YY_CAST(Type, Val) static_cast<Type> (Val)
#   define YY_REINTERPRET_CAST(Type, Val) reinterpret_cast<Type> (Val)
#  else
#   define YY_CAST(Type, Val) ((Type) (Val))
#   define YY_REINTERPRET_CAST(Type, Val) ((Type) (Val))
#  endif
# endif
# ifndef YY_NULLPTR
#  if defined __cplusplus
#   if 201103L <= __cplusplus
#    define YY_NULLPTR nullptr
#   else
#    define YY_NULLPTR 0
#   endif
#  else
#   define YY_NULLPTR ((void*)0)
#  endif
# endif

#include "parser.tab.h"
/* Symbol kind.  */
enum yysymbol_kind_t
{
  YYSYMBOL_YYEMPTY = -2,
  YYSYMBOL_YYEOF = 0,                      /* "end of file"  */
  YYSYMBOL_YYerror = 1,                    /* error  */
  YYSYMBOL_YYUNDEF = 2,                    /* "invalid token"  */
  YYSYMBOL_ID = 3,                         /* "identificador"  */
  YYSYMBOL_MAIN = 4,                       /* "main"  */
  YYSYMBOL_LIBNAME = 5,                    /* "libreria"  */
  YYSYMBOL_INT_LIT = 6,                    /* "constante entera"  */
  YYSYMBOL_FLOAT_LIT = 7,                  /* "constante flotante"  */
  YYSYMBOL_STRING_LIT = 8,                 /* "cadena"  */
  YYSYMBOL_INT = 9,                        /* "int"  */
  YYSYMBOL_DOUBLE_T = 10,                  /* "double"  */
  YYSYMBOL_CONST = 11,                     /* "const"  */
  YYSYMBOL_RETURN = 12,                    /* "return"  */
  YYSYMBOL_IF = 13,                        /* "if"  */
  YYSYMBOL_ELSE = 14,                      /* "else"  */
  YYSYMBOL_WHILE = 15,                     /* "while"  */
  YYSYMBOL_INCLUDE = 16,                   /* "#include"  */
  YYSYMBOL_DEFINE = 17,                    /* "#define"  */
  YYSYMBOL_EQ = 18,                        /* "=="  */
  YYSYMBOL_NE = 19,                        /* "!="  */
  YYSYMBOL_LE = 20,                        /* "<="  */
  YYSYMBOL_GE = 21,                        /* ">="  */
  YYSYMBOL_AND = 22,                       /* "&&"  */
  YYSYMBOL_OR = 23,                        /* "||"  */
  YYSYMBOL_LOWER_THAN_ELSE = 24,           /* LOWER_THAN_ELSE  */
  YYSYMBOL_25_ = 25,                       /* '<'  */
  YYSYMBOL_26_ = 26,                       /* '>'  */
  YYSYMBOL_27_ = 27,                       /* '+'  */
  YYSYMBOL_28_ = 28,                       /* '-'  */
  YYSYMBOL_29_ = 29,                       /* '*'  */
  YYSYMBOL_30_ = 30,                       /* '/'  */
  YYSYMBOL_31_ = 31,                       /* '!'  */
  YYSYMBOL_UMINUS = 32,                    /* UMINUS  */
  YYSYMBOL_33_ = 33,                       /* ';'  */
  YYSYMBOL_34_ = 34,                       /* '}'  */
  YYSYMBOL_35_ = 35,                       /* '='  */
  YYSYMBOL_36_ = 36,                       /* '('  */
  YYSYMBOL_37_ = 37,                       /* ')'  */
  YYSYMBOL_38_ = 38,                       /* '{'  */
  YYSYMBOL_39_ = 39,                       /* ','  */
  YYSYMBOL_YYACCEPT = 40,                  /* $accept  */
  YYSYMBOL_programa = 41,                  /* programa  */
  YYSYMBOL_lista_global = 42,              /* lista_global  */
  YYSYMBOL_elemento_global = 43,           /* elemento_global  */
  YYSYMBOL_directiva_include = 44,         /* directiva_include  */
  YYSYMBOL_directiva_define = 45,          /* directiva_define  */
  YYSYMBOL_literal_num = 46,               /* literal_num  */
  YYSYMBOL_tipo = 47,                      /* tipo  */
  YYSYMBOL_decl_const = 48,                /* decl_const  */
  YYSYMBOL_decl_var = 49,                  /* decl_var  */
  YYSYMBOL_nombre_func = 50,               /* nombre_func  */
  YYSYMBOL_encabezado = 51,                /* encabezado  */
  YYSYMBOL_52_1 = 52,                      /* $@1  */
  YYSYMBOL_def_funcion = 53,               /* def_funcion  */
  YYSYMBOL_lista_params_opt = 54,          /* lista_params_opt  */
  YYSYMBOL_lista_params = 55,              /* lista_params  */
  YYSYMBOL_param = 56,                     /* param  */
  YYSYMBOL_lista_sent = 57,                /* lista_sent  */
  YYSYMBOL_sentencia = 58,                 /* sentencia  */
  YYSYMBOL_bloque = 59,                    /* bloque  */
  YYSYMBOL_60_2 = 60,                      /* $@2  */
  YYSYMBOL_sent_if = 61,                   /* sent_if  */
  YYSYMBOL_cond_if = 62,                   /* cond_if  */
  YYSYMBOL_63_3 = 63,                      /* $@3  */
  YYSYMBOL_64_4 = 64,                      /* $@4  */
  YYSYMBOL_sent_while = 65,                /* sent_while  */
  YYSYMBOL_cond_while = 66,                /* cond_while  */
  YYSYMBOL_67_5 = 67,                      /* $@5  */
  YYSYMBOL_68_6 = 68,                      /* $@6  */
  YYSYMBOL_expr = 69,                      /* expr  */
  YYSYMBOL_lista_args_opt = 70,            /* lista_args_opt  */
  YYSYMBOL_lista_args = 71                 /* lista_args  */
};
typedef enum yysymbol_kind_t yysymbol_kind_t;




#ifdef short
# undef short
#endif

/* On compilers that do not define __PTRDIFF_MAX__ etc., make sure
   <limits.h> and (if available) <stdint.h> are included
   so that the code can choose integer types of a good width.  */

#ifndef __PTRDIFF_MAX__
# include <limits.h> /* INFRINGES ON USER NAME SPACE */
# if defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stdint.h> /* INFRINGES ON USER NAME SPACE */
#  define YY_STDINT_H
# endif
#endif

/* Narrow types that promote to a signed type and that can represent a
   signed or unsigned integer of at least N bits.  In tables they can
   save space and decrease cache pressure.  Promoting to a signed type
   helps avoid bugs in integer arithmetic.  */

#ifdef __INT_LEAST8_MAX__
typedef __INT_LEAST8_TYPE__ yytype_int8;
#elif defined YY_STDINT_H
typedef int_least8_t yytype_int8;
#else
typedef signed char yytype_int8;
#endif

#ifdef __INT_LEAST16_MAX__
typedef __INT_LEAST16_TYPE__ yytype_int16;
#elif defined YY_STDINT_H
typedef int_least16_t yytype_int16;
#else
typedef short yytype_int16;
#endif

/* Work around bug in HP-UX 11.23, which defines these macros
   incorrectly for preprocessor constants.  This workaround can likely
   be removed in 2023, as HPE has promised support for HP-UX 11.23
   (aka HP-UX 11i v2) only through the end of 2022; see Table 2 of
   <https://h20195.www2.hpe.com/V2/getpdf.aspx/4AA4-7673ENW.pdf>.  */
#ifdef __hpux
# undef UINT_LEAST8_MAX
# undef UINT_LEAST16_MAX
# define UINT_LEAST8_MAX 255
# define UINT_LEAST16_MAX 65535
#endif

#if defined __UINT_LEAST8_MAX__ && __UINT_LEAST8_MAX__ <= __INT_MAX__
typedef __UINT_LEAST8_TYPE__ yytype_uint8;
#elif (!defined __UINT_LEAST8_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST8_MAX <= INT_MAX)
typedef uint_least8_t yytype_uint8;
#elif !defined __UINT_LEAST8_MAX__ && UCHAR_MAX <= INT_MAX
typedef unsigned char yytype_uint8;
#else
typedef short yytype_uint8;
#endif

#if defined __UINT_LEAST16_MAX__ && __UINT_LEAST16_MAX__ <= __INT_MAX__
typedef __UINT_LEAST16_TYPE__ yytype_uint16;
#elif (!defined __UINT_LEAST16_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST16_MAX <= INT_MAX)
typedef uint_least16_t yytype_uint16;
#elif !defined __UINT_LEAST16_MAX__ && USHRT_MAX <= INT_MAX
typedef unsigned short yytype_uint16;
#else
typedef int yytype_uint16;
#endif

#ifndef YYPTRDIFF_T
# if defined __PTRDIFF_TYPE__ && defined __PTRDIFF_MAX__
#  define YYPTRDIFF_T __PTRDIFF_TYPE__
#  define YYPTRDIFF_MAXIMUM __PTRDIFF_MAX__
# elif defined PTRDIFF_MAX
#  ifndef ptrdiff_t
#   include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  endif
#  define YYPTRDIFF_T ptrdiff_t
#  define YYPTRDIFF_MAXIMUM PTRDIFF_MAX
# else
#  define YYPTRDIFF_T long
#  define YYPTRDIFF_MAXIMUM LONG_MAX
# endif
#endif

#ifndef YYSIZE_T
# ifdef __SIZE_TYPE__
#  define YYSIZE_T __SIZE_TYPE__
# elif defined size_t
#  define YYSIZE_T size_t
# elif defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  define YYSIZE_T size_t
# else
#  define YYSIZE_T unsigned
# endif
#endif

#define YYSIZE_MAXIMUM                                  \
  YY_CAST (YYPTRDIFF_T,                                 \
           (YYPTRDIFF_MAXIMUM < YY_CAST (YYSIZE_T, -1)  \
            ? YYPTRDIFF_MAXIMUM                         \
            : YY_CAST (YYSIZE_T, -1)))

#define YYSIZEOF(X) YY_CAST (YYPTRDIFF_T, sizeof (X))


/* Stored state numbers (used for stacks). */
typedef yytype_uint8 yy_state_t;

/* State numbers in computations.  */
typedef int yy_state_fast_t;

#ifndef YY_
# if defined YYENABLE_NLS && YYENABLE_NLS
#  if ENABLE_NLS
#   include <libintl.h> /* INFRINGES ON USER NAME SPACE */
#   define YY_(Msgid) dgettext ("bison-runtime", Msgid)
#  endif
# endif
# ifndef YY_
#  define YY_(Msgid) Msgid
# endif
#endif


#ifndef YY_ATTRIBUTE_PURE
# if defined __GNUC__ && 2 < __GNUC__ + (96 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_PURE __attribute__ ((__pure__))
# else
#  define YY_ATTRIBUTE_PURE
# endif
#endif

#ifndef YY_ATTRIBUTE_UNUSED
# if defined __GNUC__ && 2 < __GNUC__ + (7 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_UNUSED __attribute__ ((__unused__))
# else
#  define YY_ATTRIBUTE_UNUSED
# endif
#endif

/* Suppress unused-variable warnings by "using" E.  */
#if ! defined lint || defined __GNUC__
# define YY_USE(E) ((void) (E))
#else
# define YY_USE(E) /* empty */
#endif

/* Suppress an incorrect diagnostic about yylval being uninitialized.  */
#if defined __GNUC__ && ! defined __ICC && 406 <= __GNUC__ * 100 + __GNUC_MINOR__
# if __GNUC__ * 100 + __GNUC_MINOR__ < 407
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")
# else
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")              \
    _Pragma ("GCC diagnostic ignored \"-Wmaybe-uninitialized\"")
# endif
# define YY_IGNORE_MAYBE_UNINITIALIZED_END      \
    _Pragma ("GCC diagnostic pop")
#else
# define YY_INITIAL_VALUE(Value) Value
#endif
#ifndef YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_END
#endif
#ifndef YY_INITIAL_VALUE
# define YY_INITIAL_VALUE(Value) /* Nothing. */
#endif

#if defined __cplusplus && defined __GNUC__ && ! defined __ICC && 6 <= __GNUC__
# define YY_IGNORE_USELESS_CAST_BEGIN                          \
    _Pragma ("GCC diagnostic push")                            \
    _Pragma ("GCC diagnostic ignored \"-Wuseless-cast\"")
# define YY_IGNORE_USELESS_CAST_END            \
    _Pragma ("GCC diagnostic pop")
#endif
#ifndef YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_END
#endif


#define YY_ASSERT(E) ((void) (0 && (E)))

#if 1

/* The parser invokes alloca or malloc; define the necessary symbols.  */

# ifdef YYSTACK_USE_ALLOCA
#  if YYSTACK_USE_ALLOCA
#   ifdef __GNUC__
#    define YYSTACK_ALLOC __builtin_alloca
#   elif defined __BUILTIN_VA_ARG_INCR
#    include <alloca.h> /* INFRINGES ON USER NAME SPACE */
#   elif defined _AIX
#    define YYSTACK_ALLOC __alloca
#   elif defined _MSC_VER
#    include <malloc.h> /* INFRINGES ON USER NAME SPACE */
#    define alloca _alloca
#   else
#    define YYSTACK_ALLOC alloca
#    if ! defined _ALLOCA_H && ! defined EXIT_SUCCESS
#     include <stdlib.h> /* INFRINGES ON USER NAME SPACE */
      /* Use EXIT_SUCCESS as a witness for stdlib.h.  */
#     ifndef EXIT_SUCCESS
#      define EXIT_SUCCESS 0
#     endif
#    endif
#   endif
#  endif
# endif

# ifdef YYSTACK_ALLOC
   /* Pacify GCC's 'empty if-body' warning.  */
#  define YYSTACK_FREE(Ptr) do { /* empty */; } while (0)
#  ifndef YYSTACK_ALLOC_MAXIMUM
    /* The OS might guarantee only one guard page at the bottom of the stack,
       and a page size can be as small as 4096 bytes.  So we cannot safely
       invoke alloca (N) if N exceeds 4096.  Use a slightly smaller number
       to allow for a few compiler-allocated temporary stack slots.  */
#   define YYSTACK_ALLOC_MAXIMUM 4032 /* reasonable circa 2006 */
#  endif
# else
#  define YYSTACK_ALLOC YYMALLOC
#  define YYSTACK_FREE YYFREE
#  ifndef YYSTACK_ALLOC_MAXIMUM
#   define YYSTACK_ALLOC_MAXIMUM YYSIZE_MAXIMUM
#  endif
#  if (defined __cplusplus && ! defined EXIT_SUCCESS \
       && ! ((defined YYMALLOC || defined malloc) \
             && (defined YYFREE || defined free)))
#   include <stdlib.h> /* INFRINGES ON USER NAME SPACE */
#   ifndef EXIT_SUCCESS
#    define EXIT_SUCCESS 0
#   endif
#  endif
#  ifndef YYMALLOC
#   define YYMALLOC malloc
#   if ! defined malloc && ! defined EXIT_SUCCESS
void *malloc (YYSIZE_T); /* INFRINGES ON USER NAME SPACE */
#   endif
#  endif
#  ifndef YYFREE
#   define YYFREE free
#   if ! defined free && ! defined EXIT_SUCCESS
void free (void *); /* INFRINGES ON USER NAME SPACE */
#   endif
#  endif
# endif
#endif /* 1 */

#if (! defined yyoverflow \
     && (! defined __cplusplus \
         || (defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL \
             && defined YYSTYPE_IS_TRIVIAL && YYSTYPE_IS_TRIVIAL)))

/* A type that is properly aligned for any stack member.  */
union yyalloc
{
  yy_state_t yyss_alloc;
  YYSTYPE yyvs_alloc;
  YYLTYPE yyls_alloc;
};

/* The size of the maximum gap between one aligned stack and the next.  */
# define YYSTACK_GAP_MAXIMUM (YYSIZEOF (union yyalloc) - 1)

/* The size of an array large to enough to hold all stacks, each with
   N elements.  */
# define YYSTACK_BYTES(N) \
     ((N) * (YYSIZEOF (yy_state_t) + YYSIZEOF (YYSTYPE) \
             + YYSIZEOF (YYLTYPE)) \
      + 2 * YYSTACK_GAP_MAXIMUM)

# define YYCOPY_NEEDED 1

/* Relocate STACK from its old location to the new one.  The
   local variables YYSIZE and YYSTACKSIZE give the old and new number of
   elements in the stack, and YYPTR gives the new location of the
   stack.  Advance YYPTR to a properly aligned location for the next
   stack.  */
# define YYSTACK_RELOCATE(Stack_alloc, Stack)                           \
    do                                                                  \
      {                                                                 \
        YYPTRDIFF_T yynewbytes;                                         \
        YYCOPY (&yyptr->Stack_alloc, Stack, yysize);                    \
        Stack = &yyptr->Stack_alloc;                                    \
        yynewbytes = yystacksize * YYSIZEOF (*Stack) + YYSTACK_GAP_MAXIMUM; \
        yyptr += yynewbytes / YYSIZEOF (*yyptr);                        \
      }                                                                 \
    while (0)

#endif

#if defined YYCOPY_NEEDED && YYCOPY_NEEDED
/* Copy COUNT objects from SRC to DST.  The source and destination do
   not overlap.  */
# ifndef YYCOPY
#  if defined __GNUC__ && 1 < __GNUC__
#   define YYCOPY(Dst, Src, Count) \
      __builtin_memcpy (Dst, Src, YY_CAST (YYSIZE_T, (Count)) * sizeof (*(Src)))
#  else
#   define YYCOPY(Dst, Src, Count)              \
      do                                        \
        {                                       \
          YYPTRDIFF_T yyi;                      \
          for (yyi = 0; yyi < (Count); yyi++)   \
            (Dst)[yyi] = (Src)[yyi];            \
        }                                       \
      while (0)
#  endif
# endif
#endif /* !YYCOPY_NEEDED */

/* YYFINAL -- State number of the termination state.  */
#define YYFINAL  3
/* YYLAST -- Last index in YYTABLE.  */
#define YYLAST   370

/* YYNTOKENS -- Number of terminals.  */
#define YYNTOKENS  40
/* YYNNTS -- Number of nonterminals.  */
#define YYNNTS  32
/* YYNRULES -- Number of rules.  */
#define YYNRULES  84
/* YYNSTATES -- Number of states.  */
#define YYNSTATES  147

/* YYMAXUTOK -- Last valid token kind.  */
#define YYMAXUTOK   280


/* YYTRANSLATE(TOKEN-NUM) -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex, with out-of-bounds checking.  */
#define YYTRANSLATE(YYX)                                \
  (0 <= (YYX) && (YYX) <= YYMAXUTOK                     \
   ? YY_CAST (yysymbol_kind_t, yytranslate[YYX])        \
   : YYSYMBOL_YYUNDEF)

/* YYTRANSLATE[TOKEN-NUM] -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex.  */
static const yytype_int8 yytranslate[] =
{
       0,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,    31,     2,     2,     2,     2,     2,     2,
      36,    37,    29,    27,    39,    28,     2,    30,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,    33,
      25,    35,    26,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,    38,     2,    34,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     1,     2,     3,     4,
       5,     6,     7,     8,     9,    10,    11,    12,    13,    14,
      15,    16,    17,    18,    19,    20,    21,    22,    23,    24,
      32
};

#if YYDEBUG
/* YYRLINE[YYN] -- Source line where rule number YYN was defined.  */
static const yytype_int16 yyrline[] =
{
       0,   296,   296,   305,   306,   310,   311,   312,   313,   314,
     315,   322,   327,   332,   333,   334,   335,   342,   343,   347,
     349,   354,   356,   358,   366,   367,   371,   371,   373,   386,
     391,   392,   396,   397,   401,   408,   409,   413,   414,   415,
     417,   418,   419,   420,   421,   423,   426,   427,   432,   432,
     438,   439,   443,   443,   443,   444,   450,   454,   454,   454,
     455,   463,   464,   465,   466,   467,   468,   469,   470,   471,
     472,   473,   474,   475,   477,   479,   480,   481,   482,   483,
     485,   490,   491,   495,   496
};
#endif

/** Accessing symbol of state STATE.  */
#define YY_ACCESSING_SYMBOL(State) YY_CAST (yysymbol_kind_t, yystos[State])

#if 1
/* The user-facing name of the symbol whose (internal) number is
   YYSYMBOL.  No bounds checking.  */
static const char *yysymbol_name (yysymbol_kind_t yysymbol) YY_ATTRIBUTE_UNUSED;

/* YYTNAME[SYMBOL-NUM] -- String name of the symbol SYMBOL-NUM.
   First, the terminals, then, starting at YYNTOKENS, nonterminals.  */
static const char *const yytname[] =
{
  "\"end of file\"", "error", "\"invalid token\"", "\"identificador\"",
  "\"main\"", "\"libreria\"", "\"constante entera\"",
  "\"constante flotante\"", "\"cadena\"", "\"int\"", "\"double\"",
  "\"const\"", "\"return\"", "\"if\"", "\"else\"", "\"while\"",
  "\"#include\"", "\"#define\"", "\"==\"", "\"!=\"", "\"<=\"", "\">=\"",
  "\"&&\"", "\"||\"", "LOWER_THAN_ELSE", "'<'", "'>'", "'+'", "'-'", "'*'",
  "'/'", "'!'", "UMINUS", "';'", "'}'", "'='", "'('", "')'", "'{'", "','",
  "$accept", "programa", "lista_global", "elemento_global",
  "directiva_include", "directiva_define", "literal_num", "tipo",
  "decl_const", "decl_var", "nombre_func", "encabezado", "$@1",
  "def_funcion", "lista_params_opt", "lista_params", "param", "lista_sent",
  "sentencia", "bloque", "$@2", "sent_if", "cond_if", "$@3", "$@4",
  "sent_while", "cond_while", "$@5", "$@6", "expr", "lista_args_opt",
  "lista_args", YY_NULLPTR
};

static const char *
yysymbol_name (yysymbol_kind_t yysymbol)
{
  return yytname[yysymbol];
}
#endif

#define YYPACT_NINF (-73)

#define yypact_value_is_default(Yyn) \
  ((Yyn) == YYPACT_NINF)

#define YYTABLE_NINF (-58)

#define yytable_value_is_error(Yyn) \
  0

/* YYPACT[STATE-NUM] -- Index in YYTABLE of the portion describing
   STATE-NUM.  */
static const yytype_int16 yypact[] =
{
     -73,    12,   233,   -73,   -15,   -73,   -73,    25,    -4,    17,
     -73,   -73,   -73,    44,   -73,     4,   -73,   -73,   -73,    67,
     -73,    -1,   -73,   -73,    39,   -73,    43,   -73,   -73,    61,
     -73,     6,    76,    38,   -73,   -73,    53,    25,    47,    36,
     -73,   -73,   -73,   199,    58,    59,   209,   209,   -73,   -73,
     209,   -73,    93,   -73,   -73,   -73,   -73,   -73,   -73,   234,
      65,    66,   250,   -73,    96,    64,    69,   -73,   -73,   209,
     209,   -73,   266,   157,   144,   183,   144,   -73,   -73,     3,
     -73,   -24,   209,   209,   209,   209,   209,   209,   209,   209,
     209,   209,   209,   209,   -73,   -73,   -73,   -73,   -73,    25,
     282,   314,    68,    85,   -73,    78,   209,    89,    91,   209,
     -73,   -73,   110,   -73,   193,   106,   106,    35,    35,   340,
     327,    35,    35,    63,    63,   -73,   -73,   -73,   -73,   -73,
     209,   -73,   314,   144,   -73,   314,   -73,    73,   298,   314,
      92,   -73,   100,   -73,   -73,   -73,   -73
};

/* YYDEFACT[STATE-NUM] -- Default reduction number in state STATE-NUM.
   Performed when YYTABLE does not specify something else to do.  Zero
   means the default is an error.  */
static const yytype_int8 yydefact[] =
{
       3,     0,     0,     1,     0,    17,    18,     0,     0,     0,
       4,     5,     6,     0,     7,     0,     8,     9,    10,     0,
      11,     0,    24,    25,     0,    35,     0,    13,    14,     0,
      12,     0,     0,     0,    15,    16,     0,    30,     0,    79,
      76,    77,    78,     0,     0,     0,     0,     0,    41,    29,
       0,    48,     0,    38,    37,    36,    46,    42,    43,     0,
       0,    79,     0,    28,     0,     0,    31,    32,    47,     0,
      81,    45,     0,     0,     0,     0,     0,    74,    73,     0,
      35,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,     0,    40,    20,    19,    34,    27,     0,
       0,    83,     0,    82,    44,     0,     0,    50,     0,     0,
      56,    75,     0,    21,     0,    63,    64,    67,    68,    62,
      61,    65,    66,    69,    70,    71,    72,    33,    39,    80,
       0,    55,    53,     0,    60,    58,    49,     0,     0,    84,
       0,    51,     0,    23,    22,    54,    59
};

/* YYPGOTO[NTERM-NUM].  */
static const yytype_int16 yypgoto[] =
{
     -73,   -73,   -73,   -73,   -73,   -73,   -73,     1,   128,   -73,
     -73,   -73,   -73,   -73,   -73,   -73,    40,    60,   -72,   -73,
     -73,   -73,   -73,   -73,   -73,   -73,   -73,   -73,   -73,   -33,
     -73,   -73
};

/* YYDEFGOTO[NTERM-NUM].  */
static const yytype_uint8 yydefgoto[] =
{
       0,     1,     2,    10,    11,    12,    30,    52,    53,    54,
      24,    15,    37,    16,    65,    66,    67,    32,    55,    56,
      80,    57,    74,   106,   140,    58,    76,   109,   142,    59,
     102,   103
};

/* YYTABLE[YYPACT[STATE-NUM]] -- What to do in state STATE-NUM.  If
   positive, shift that token.  If negative, reduce the rule whose
   number is the opposite.  If YYTABLE_NINF, syntax error.  */
static const yytype_int16 yytable[] =
{
      62,    20,   107,    13,   110,    27,    28,    36,    19,   113,
      72,   114,     3,    77,    78,   -26,   -26,    79,    17,    18,
      21,    82,    83,    84,    85,    86,    87,    29,    88,    89,
      90,    91,    92,    93,     5,     6,   100,   101,    64,    60,
     111,    61,    25,   -26,    40,    41,    42,    22,    23,   115,
     116,   117,   118,   119,   120,   121,   122,   123,   124,   125,
     126,   141,    90,    91,    92,    93,    46,    34,    35,    47,
      26,    69,    70,   132,    50,    31,   135,    38,    33,    39,
      68,   138,    40,    41,    42,     5,     6,     7,    43,    44,
      63,    45,    92,    93,    73,    75,    81,   139,    95,    97,
      64,    98,    70,   133,    46,   129,   143,    47,    99,    48,
      49,    38,    50,    39,    51,   131,    40,    41,    42,     5,
       6,     7,    43,    44,   130,    45,    84,    85,   134,   145,
      14,    88,    89,    90,    91,    92,    93,   146,    46,   127,
     112,    47,     0,    48,   136,    38,    50,    39,    51,     0,
      40,    41,    42,     5,     6,     7,    43,    44,   105,    45,
     -52,     0,     0,   -52,   -52,   -52,     0,     0,     0,     0,
       0,     0,    46,     0,     0,    47,     0,    48,     0,     0,
      50,     0,    51,     0,   108,   -52,   -57,     0,   -52,   -57,
     -57,   -57,     0,   -52,   137,     0,    61,     0,     0,    40,
      41,    42,    61,     0,     0,    40,    41,    42,     0,     0,
       0,   -57,    61,     0,   -57,    40,    41,    42,     0,   -57,
       0,    46,     0,     0,    47,     0,     0,    46,     0,    50,
      47,     0,    71,    -2,     4,    50,     0,    46,     0,     0,
      47,     0,     5,     6,     7,    50,     0,     0,     0,     8,
       9,     0,    82,    83,    84,    85,    86,    87,     0,    88,
      89,    90,    91,    92,    93,     0,     0,    94,    82,    83,
      84,    85,    86,    87,     0,    88,    89,    90,    91,    92,
      93,     0,     0,    96,    82,    83,    84,    85,    86,    87,
       0,    88,    89,    90,    91,    92,    93,     0,     0,   104,
      82,    83,    84,    85,    86,    87,     0,    88,    89,    90,
      91,    92,    93,     0,     0,   128,    82,    83,    84,    85,
      86,    87,     0,    88,    89,    90,    91,    92,    93,     0,
       0,   144,    82,    83,    84,    85,    86,    87,     0,    88,
      89,    90,    91,    92,    93,    82,    83,    84,    85,    86,
       0,     0,    88,    89,    90,    91,    92,    93,    82,    83,
      84,    85,     0,     0,     0,    88,    89,    90,    91,    92,
      93
};

static const yytype_int16 yycheck[] =
{
      33,     5,    74,     2,    76,     6,     7,     1,     7,    33,
      43,    35,     0,    46,    47,     9,    10,    50,    33,    34,
       3,    18,    19,    20,    21,    22,    23,    28,    25,    26,
      27,    28,    29,    30,     9,    10,    69,    70,    37,     1,
      37,     3,    38,    37,     6,     7,     8,     3,     4,    82,
      83,    84,    85,    86,    87,    88,    89,    90,    91,    92,
      93,   133,    27,    28,    29,    30,    28,     6,     7,    31,
       3,    35,    36,   106,    36,    36,   109,     1,    35,     3,
      33,   114,     6,     7,     8,     9,    10,    11,    12,    13,
      37,    15,    29,    30,    36,    36,     3,   130,    33,     3,
      99,    37,    36,    14,    28,    37,    33,    31,    39,    33,
      34,     1,    36,     3,    38,    37,     6,     7,     8,     9,
      10,    11,    12,    13,    39,    15,    20,    21,    37,    37,
       2,    25,    26,    27,    28,    29,    30,    37,    28,    99,
      80,    31,    -1,    33,    34,     1,    36,     3,    38,    -1,
       6,     7,     8,     9,    10,    11,    12,    13,     1,    15,
       3,    -1,    -1,     6,     7,     8,    -1,    -1,    -1,    -1,
      -1,    -1,    28,    -1,    -1,    31,    -1,    33,    -1,    -1,
      36,    -1,    38,    -1,     1,    28,     3,    -1,    31,     6,
       7,     8,    -1,    36,     1,    -1,     3,    -1,    -1,     6,
       7,     8,     3,    -1,    -1,     6,     7,     8,    -1,    -1,
      -1,    28,     3,    -1,    31,     6,     7,     8,    -1,    36,
      -1,    28,    -1,    -1,    31,    -1,    -1,    28,    -1,    36,
      31,    -1,    33,     0,     1,    36,    -1,    28,    -1,    -1,
      31,    -1,     9,    10,    11,    36,    -1,    -1,    -1,    16,
      17,    -1,    18,    19,    20,    21,    22,    23,    -1,    25,
      26,    27,    28,    29,    30,    -1,    -1,    33,    18,    19,
      20,    21,    22,    23,    -1,    25,    26,    27,    28,    29,
      30,    -1,    -1,    33,    18,    19,    20,    21,    22,    23,
      -1,    25,    26,    27,    28,    29,    30,    -1,    -1,    33,
      18,    19,    20,    21,    22,    23,    -1,    25,    26,    27,
      28,    29,    30,    -1,    -1,    33,    18,    19,    20,    21,
      22,    23,    -1,    25,    26,    27,    28,    29,    30,    -1,
      -1,    33,    18,    19,    20,    21,    22,    23,    -1,    25,
      26,    27,    28,    29,    30,    18,    19,    20,    21,    22,
      -1,    -1,    25,    26,    27,    28,    29,    30,    18,    19,
      20,    21,    -1,    -1,    -1,    25,    26,    27,    28,    29,
      30
};

/* YYSTOS[STATE-NUM] -- The symbol kind of the accessing symbol of
   state STATE-NUM.  */
static const yytype_int8 yystos[] =
{
       0,    41,    42,     0,     1,     9,    10,    11,    16,    17,
      43,    44,    45,    47,    48,    51,    53,    33,    34,    47,
       5,     3,     3,     4,    50,    38,     3,     6,     7,    28,
      46,    36,    57,    35,     6,     7,     1,    52,     1,     3,
       6,     7,     8,    12,    13,    15,    28,    31,    33,    34,
      36,    38,    47,    48,    49,    58,    59,    61,    65,    69,
       1,     3,    69,    37,    47,    54,    55,    56,    33,    35,
      36,    33,    69,    36,    62,    36,    66,    69,    69,    69,
      60,     3,    18,    19,    20,    21,    22,    23,    25,    26,
      27,    28,    29,    30,    33,    33,    33,     3,    37,    39,
      69,    69,    70,    71,    33,     1,    63,    58,     1,    67,
      58,    37,    57,    33,    35,    69,    69,    69,    69,    69,
      69,    69,    69,    69,    69,    69,    69,    56,    33,    37,
      39,    37,    69,    14,    37,    69,    34,     1,    69,    69,
      64,    58,    68,    33,    33,    37,    37
};

/* YYR1[RULE-NUM] -- Symbol kind of the left-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr1[] =
{
       0,    40,    41,    42,    42,    43,    43,    43,    43,    43,
      43,    44,    45,    46,    46,    46,    46,    47,    47,    48,
      48,    49,    49,    49,    50,    50,    52,    51,    51,    53,
      54,    54,    55,    55,    56,    57,    57,    58,    58,    58,
      58,    58,    58,    58,    58,    58,    58,    58,    60,    59,
      61,    61,    63,    64,    62,    62,    65,    67,    68,    66,
      66,    69,    69,    69,    69,    69,    69,    69,    69,    69,
      69,    69,    69,    69,    69,    69,    69,    69,    69,    69,
      69,    70,    70,    71,    71
};

/* YYR2[RULE-NUM] -- Number of symbols on the right-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr2[] =
{
       0,     2,     1,     0,     2,     1,     1,     1,     1,     2,
       2,     2,     3,     1,     1,     2,     2,     1,     1,     6,
       6,     3,     5,     5,     1,     1,     0,     6,     5,     4,
       0,     1,     1,     3,     2,     0,     2,     1,     1,     4,
       2,     1,     1,     1,     3,     2,     1,     2,     0,     4,
       3,     5,     0,     0,     5,     3,     3,     0,     0,     5,
       3,     3,     3,     3,     3,     3,     3,     3,     3,     3,
       3,     3,     3,     2,     2,     3,     1,     1,     1,     1,
       4,     0,     1,     1,     3
};


enum { YYENOMEM = -2 };

#define yyerrok         (yyerrstatus = 0)
#define yyclearin       (yychar = YYEMPTY)

#define YYACCEPT        goto yyacceptlab
#define YYABORT         goto yyabortlab
#define YYERROR         goto yyerrorlab
#define YYNOMEM         goto yyexhaustedlab


#define YYRECOVERING()  (!!yyerrstatus)

#define YYBACKUP(Token, Value)                                    \
  do                                                              \
    if (yychar == YYEMPTY)                                        \
      {                                                           \
        yychar = (Token);                                         \
        yylval = (Value);                                         \
        YYPOPSTACK (yylen);                                       \
        yystate = *yyssp;                                         \
        goto yybackup;                                            \
      }                                                           \
    else                                                          \
      {                                                           \
        yyerror (YY_("syntax error: cannot back up")); \
        YYERROR;                                                  \
      }                                                           \
  while (0)

/* Backward compatibility with an undocumented macro.
   Use YYerror or YYUNDEF. */
#define YYERRCODE YYUNDEF

/* YYLLOC_DEFAULT -- Set CURRENT to span from RHS[1] to RHS[N].
   If N is 0, then set CURRENT to the empty location which ends
   the previous symbol: RHS[0] (always defined).  */

#ifndef YYLLOC_DEFAULT
# define YYLLOC_DEFAULT(Current, Rhs, N)                                \
    do                                                                  \
      if (N)                                                            \
        {                                                               \
          (Current).first_line   = YYRHSLOC (Rhs, 1).first_line;        \
          (Current).first_column = YYRHSLOC (Rhs, 1).first_column;      \
          (Current).last_line    = YYRHSLOC (Rhs, N).last_line;         \
          (Current).last_column  = YYRHSLOC (Rhs, N).last_column;       \
        }                                                               \
      else                                                              \
        {                                                               \
          (Current).first_line   = (Current).last_line   =              \
            YYRHSLOC (Rhs, 0).last_line;                                \
          (Current).first_column = (Current).last_column =              \
            YYRHSLOC (Rhs, 0).last_column;                              \
        }                                                               \
    while (0)
#endif

#define YYRHSLOC(Rhs, K) ((Rhs)[K])


/* Enable debugging if requested.  */
#if YYDEBUG

# ifndef YYFPRINTF
#  include <stdio.h> /* INFRINGES ON USER NAME SPACE */
#  define YYFPRINTF fprintf
# endif

# define YYDPRINTF(Args)                        \
do {                                            \
  if (yydebug)                                  \
    YYFPRINTF Args;                             \
} while (0)


/* YYLOCATION_PRINT -- Print the location on the stream.
   This macro was not mandated originally: define only if we know
   we won't break user code: when these are the locations we know.  */

# ifndef YYLOCATION_PRINT

#  if defined YY_LOCATION_PRINT

   /* Temporary convenience wrapper in case some people defined the
      undocumented and private YY_LOCATION_PRINT macros.  */
#   define YYLOCATION_PRINT(File, Loc)  YY_LOCATION_PRINT(File, *(Loc))

#  elif defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL

/* Print *YYLOCP on YYO.  Private, do not rely on its existence. */

YY_ATTRIBUTE_UNUSED
static int
yy_location_print_ (FILE *yyo, YYLTYPE const * const yylocp)
{
  int res = 0;
  int end_col = 0 != yylocp->last_column ? yylocp->last_column - 1 : 0;
  if (0 <= yylocp->first_line)
    {
      res += YYFPRINTF (yyo, "%d", yylocp->first_line);
      if (0 <= yylocp->first_column)
        res += YYFPRINTF (yyo, ".%d", yylocp->first_column);
    }
  if (0 <= yylocp->last_line)
    {
      if (yylocp->first_line < yylocp->last_line)
        {
          res += YYFPRINTF (yyo, "-%d", yylocp->last_line);
          if (0 <= end_col)
            res += YYFPRINTF (yyo, ".%d", end_col);
        }
      else if (0 <= end_col && yylocp->first_column < end_col)
        res += YYFPRINTF (yyo, "-%d", end_col);
    }
  return res;
}

#   define YYLOCATION_PRINT  yy_location_print_

    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT(File, Loc)  YYLOCATION_PRINT(File, &(Loc))

#  else

#   define YYLOCATION_PRINT(File, Loc) ((void) 0)
    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT  YYLOCATION_PRINT

#  endif
# endif /* !defined YYLOCATION_PRINT */


# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)                    \
do {                                                                      \
  if (yydebug)                                                            \
    {                                                                     \
      YYFPRINTF (stderr, "%s ", Title);                                   \
      yy_symbol_print (stderr,                                            \
                  Kind, Value, Location); \
      YYFPRINTF (stderr, "\n");                                           \
    }                                                                     \
} while (0)


/*-----------------------------------.
| Print this symbol's value on YYO.  |
`-----------------------------------*/

static void
yy_symbol_value_print (FILE *yyo,
                       yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp)
{
  FILE *yyoutput = yyo;
  YY_USE (yyoutput);
  YY_USE (yylocationp);
  if (!yyvaluep)
    return;
  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  YY_USE (yykind);
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}


/*---------------------------.
| Print this symbol on YYO.  |
`---------------------------*/

static void
yy_symbol_print (FILE *yyo,
                 yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp)
{
  YYFPRINTF (yyo, "%s %s (",
             yykind < YYNTOKENS ? "token" : "nterm", yysymbol_name (yykind));

  YYLOCATION_PRINT (yyo, yylocationp);
  YYFPRINTF (yyo, ": ");
  yy_symbol_value_print (yyo, yykind, yyvaluep, yylocationp);
  YYFPRINTF (yyo, ")");
}

/*------------------------------------------------------------------.
| yy_stack_print -- Print the state stack from its BOTTOM up to its |
| TOP (included).                                                   |
`------------------------------------------------------------------*/

static void
yy_stack_print (yy_state_t *yybottom, yy_state_t *yytop)
{
  YYFPRINTF (stderr, "Stack now");
  for (; yybottom <= yytop; yybottom++)
    {
      int yybot = *yybottom;
      YYFPRINTF (stderr, " %d", yybot);
    }
  YYFPRINTF (stderr, "\n");
}

# define YY_STACK_PRINT(Bottom, Top)                            \
do {                                                            \
  if (yydebug)                                                  \
    yy_stack_print ((Bottom), (Top));                           \
} while (0)


/*------------------------------------------------.
| Report that the YYRULE is going to be reduced.  |
`------------------------------------------------*/

static void
yy_reduce_print (yy_state_t *yyssp, YYSTYPE *yyvsp, YYLTYPE *yylsp,
                 int yyrule)
{
  int yylno = yyrline[yyrule];
  int yynrhs = yyr2[yyrule];
  int yyi;
  YYFPRINTF (stderr, "Reducing stack by rule %d (line %d):\n",
             yyrule - 1, yylno);
  /* The symbols being reduced.  */
  for (yyi = 0; yyi < yynrhs; yyi++)
    {
      YYFPRINTF (stderr, "   $%d = ", yyi + 1);
      yy_symbol_print (stderr,
                       YY_ACCESSING_SYMBOL (+yyssp[yyi + 1 - yynrhs]),
                       &yyvsp[(yyi + 1) - (yynrhs)],
                       &(yylsp[(yyi + 1) - (yynrhs)]));
      YYFPRINTF (stderr, "\n");
    }
}

# define YY_REDUCE_PRINT(Rule)          \
do {                                    \
  if (yydebug)                          \
    yy_reduce_print (yyssp, yyvsp, yylsp, Rule); \
} while (0)

/* Nonzero means print parse trace.  It is left uninitialized so that
   multiple parsers can coexist.  */
int yydebug;
#else /* !YYDEBUG */
# define YYDPRINTF(Args) ((void) 0)
# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)
# define YY_STACK_PRINT(Bottom, Top)
# define YY_REDUCE_PRINT(Rule)
#endif /* !YYDEBUG */


/* YYINITDEPTH -- initial size of the parser's stacks.  */
#ifndef YYINITDEPTH
# define YYINITDEPTH 200
#endif

/* YYMAXDEPTH -- maximum size the stacks can grow to (effective only
   if the built-in stack extension method is used).

   Do not make this value too large; the results are undefined if
   YYSTACK_ALLOC_MAXIMUM < YYSTACK_BYTES (YYMAXDEPTH)
   evaluated with infinite-precision integer arithmetic.  */

#ifndef YYMAXDEPTH
# define YYMAXDEPTH 10000
#endif


/* Context of a parse error.  */
typedef struct
{
  yy_state_t *yyssp;
  yysymbol_kind_t yytoken;
  YYLTYPE *yylloc;
} yypcontext_t;

/* Put in YYARG at most YYARGN of the expected tokens given the
   current YYCTX, and return the number of tokens stored in YYARG.  If
   YYARG is null, return the number of expected tokens (guaranteed to
   be less than YYNTOKENS).  Return YYENOMEM on memory exhaustion.
   Return 0 if there are more than YYARGN expected tokens, yet fill
   YYARG up to YYARGN. */
static int
yypcontext_expected_tokens (const yypcontext_t *yyctx,
                            yysymbol_kind_t yyarg[], int yyargn)
{
  /* Actual size of YYARG. */
  int yycount = 0;
  int yyn = yypact[+*yyctx->yyssp];
  if (!yypact_value_is_default (yyn))
    {
      /* Start YYX at -YYN if negative to avoid negative indexes in
         YYCHECK.  In other words, skip the first -YYN actions for
         this state because they are default actions.  */
      int yyxbegin = yyn < 0 ? -yyn : 0;
      /* Stay within bounds of both yycheck and yytname.  */
      int yychecklim = YYLAST - yyn + 1;
      int yyxend = yychecklim < YYNTOKENS ? yychecklim : YYNTOKENS;
      int yyx;
      for (yyx = yyxbegin; yyx < yyxend; ++yyx)
        if (yycheck[yyx + yyn] == yyx && yyx != YYSYMBOL_YYerror
            && !yytable_value_is_error (yytable[yyx + yyn]))
          {
            if (!yyarg)
              ++yycount;
            else if (yycount == yyargn)
              return 0;
            else
              yyarg[yycount++] = YY_CAST (yysymbol_kind_t, yyx);
          }
    }
  if (yyarg && yycount == 0 && 0 < yyargn)
    yyarg[0] = YYSYMBOL_YYEMPTY;
  return yycount;
}




#ifndef yystrlen
# if defined __GLIBC__ && defined _STRING_H
#  define yystrlen(S) (YY_CAST (YYPTRDIFF_T, strlen (S)))
# else
/* Return the length of YYSTR.  */
static YYPTRDIFF_T
yystrlen (const char *yystr)
{
  YYPTRDIFF_T yylen;
  for (yylen = 0; yystr[yylen]; yylen++)
    continue;
  return yylen;
}
# endif
#endif

#ifndef yystpcpy
# if defined __GLIBC__ && defined _STRING_H && defined _GNU_SOURCE
#  define yystpcpy stpcpy
# else
/* Copy YYSRC to YYDEST, returning the address of the terminating '\0' in
   YYDEST.  */
static char *
yystpcpy (char *yydest, const char *yysrc)
{
  char *yyd = yydest;
  const char *yys = yysrc;

  while ((*yyd++ = *yys++) != '\0')
    continue;

  return yyd - 1;
}
# endif
#endif

#ifndef yytnamerr
/* Copy to YYRES the contents of YYSTR after stripping away unnecessary
   quotes and backslashes, so that it's suitable for yyerror.  The
   heuristic is that double-quoting is unnecessary unless the string
   contains an apostrophe, a comma, or backslash (other than
   backslash-backslash).  YYSTR is taken from yytname.  If YYRES is
   null, do not copy; instead, return the length of what the result
   would have been.  */
static YYPTRDIFF_T
yytnamerr (char *yyres, const char *yystr)
{
  if (*yystr == '"')
    {
      YYPTRDIFF_T yyn = 0;
      char const *yyp = yystr;
      for (;;)
        switch (*++yyp)
          {
          case '\'':
          case ',':
            goto do_not_strip_quotes;

          case '\\':
            if (*++yyp != '\\')
              goto do_not_strip_quotes;
            else
              goto append;

          append:
          default:
            if (yyres)
              yyres[yyn] = *yyp;
            yyn++;
            break;

          case '"':
            if (yyres)
              yyres[yyn] = '\0';
            return yyn;
          }
    do_not_strip_quotes: ;
    }

  if (yyres)
    return yystpcpy (yyres, yystr) - yyres;
  else
    return yystrlen (yystr);
}
#endif


static int
yy_syntax_error_arguments (const yypcontext_t *yyctx,
                           yysymbol_kind_t yyarg[], int yyargn)
{
  /* Actual size of YYARG. */
  int yycount = 0;
  /* There are many possibilities here to consider:
     - If this state is a consistent state with a default action, then
       the only way this function was invoked is if the default action
       is an error action.  In that case, don't check for expected
       tokens because there are none.
     - The only way there can be no lookahead present (in yychar) is if
       this state is a consistent state with a default action.  Thus,
       detecting the absence of a lookahead is sufficient to determine
       that there is no unexpected or expected token to report.  In that
       case, just report a simple "syntax error".
     - Don't assume there isn't a lookahead just because this state is a
       consistent state with a default action.  There might have been a
       previous inconsistent state, consistent state with a non-default
       action, or user semantic action that manipulated yychar.
     - Of course, the expected token list depends on states to have
       correct lookahead information, and it depends on the parser not
       to perform extra reductions after fetching a lookahead from the
       scanner and before detecting a syntax error.  Thus, state merging
       (from LALR or IELR) and default reductions corrupt the expected
       token list.  However, the list is correct for canonical LR with
       one exception: it will still contain any token that will not be
       accepted due to an error action in a later state.
  */
  if (yyctx->yytoken != YYSYMBOL_YYEMPTY)
    {
      int yyn;
      if (yyarg)
        yyarg[yycount] = yyctx->yytoken;
      ++yycount;
      yyn = yypcontext_expected_tokens (yyctx,
                                        yyarg ? yyarg + 1 : yyarg, yyargn - 1);
      if (yyn == YYENOMEM)
        return YYENOMEM;
      else
        yycount += yyn;
    }
  return yycount;
}

/* Copy into *YYMSG, which is of size *YYMSG_ALLOC, an error message
   about the unexpected token YYTOKEN for the state stack whose top is
   YYSSP.

   Return 0 if *YYMSG was successfully written.  Return -1 if *YYMSG is
   not large enough to hold the message.  In that case, also set
   *YYMSG_ALLOC to the required number of bytes.  Return YYENOMEM if the
   required number of bytes is too large to store.  */
static int
yysyntax_error (YYPTRDIFF_T *yymsg_alloc, char **yymsg,
                const yypcontext_t *yyctx)
{
  enum { YYARGS_MAX = 5 };
  /* Internationalized format string. */
  const char *yyformat = YY_NULLPTR;
  /* Arguments of yyformat: reported tokens (one for the "unexpected",
     one per "expected"). */
  yysymbol_kind_t yyarg[YYARGS_MAX];
  /* Cumulated lengths of YYARG.  */
  YYPTRDIFF_T yysize = 0;

  /* Actual size of YYARG. */
  int yycount = yy_syntax_error_arguments (yyctx, yyarg, YYARGS_MAX);
  if (yycount == YYENOMEM)
    return YYENOMEM;

  switch (yycount)
    {
#define YYCASE_(N, S)                       \
      case N:                               \
        yyformat = S;                       \
        break
    default: /* Avoid compiler warnings. */
      YYCASE_(0, YY_("syntax error"));
      YYCASE_(1, YY_("syntax error, unexpected %s"));
      YYCASE_(2, YY_("syntax error, unexpected %s, expecting %s"));
      YYCASE_(3, YY_("syntax error, unexpected %s, expecting %s or %s"));
      YYCASE_(4, YY_("syntax error, unexpected %s, expecting %s or %s or %s"));
      YYCASE_(5, YY_("syntax error, unexpected %s, expecting %s or %s or %s or %s"));
#undef YYCASE_
    }

  /* Compute error message size.  Don't count the "%s"s, but reserve
     room for the terminator.  */
  yysize = yystrlen (yyformat) - 2 * yycount + 1;
  {
    int yyi;
    for (yyi = 0; yyi < yycount; ++yyi)
      {
        YYPTRDIFF_T yysize1
          = yysize + yytnamerr (YY_NULLPTR, yytname[yyarg[yyi]]);
        if (yysize <= yysize1 && yysize1 <= YYSTACK_ALLOC_MAXIMUM)
          yysize = yysize1;
        else
          return YYENOMEM;
      }
  }

  if (*yymsg_alloc < yysize)
    {
      *yymsg_alloc = 2 * yysize;
      if (! (yysize <= *yymsg_alloc
             && *yymsg_alloc <= YYSTACK_ALLOC_MAXIMUM))
        *yymsg_alloc = YYSTACK_ALLOC_MAXIMUM;
      return -1;
    }

  /* Avoid sprintf, as that infringes on the user's name space.
     Don't have undefined behavior even if the translation
     produced a string with the wrong number of "%s"s.  */
  {
    char *yyp = *yymsg;
    int yyi = 0;
    while ((*yyp = *yyformat) != '\0')
      if (*yyp == '%' && yyformat[1] == 's' && yyi < yycount)
        {
          yyp += yytnamerr (yyp, yytname[yyarg[yyi++]]);
          yyformat += 2;
        }
      else
        {
          ++yyp;
          ++yyformat;
        }
  }
  return 0;
}


/*-----------------------------------------------.
| Release the memory associated to this symbol.  |
`-----------------------------------------------*/

static void
yydestruct (const char *yymsg,
            yysymbol_kind_t yykind, YYSTYPE *yyvaluep, YYLTYPE *yylocationp)
{
  YY_USE (yyvaluep);
  YY_USE (yylocationp);
  if (!yymsg)
    yymsg = "Deleting";
  YY_SYMBOL_PRINT (yymsg, yykind, yyvaluep, yylocationp);

  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  switch (yykind)
    {
    case YYSYMBOL_ID: /* "identificador"  */
#line 276 "parser.y"
            { free(((*yyvaluep).sval)); }
#line 1600 "parser.tab.c"
        break;

    case YYSYMBOL_MAIN: /* "main"  */
#line 276 "parser.y"
            { free(((*yyvaluep).sval)); }
#line 1606 "parser.tab.c"
        break;

    case YYSYMBOL_LIBNAME: /* "libreria"  */
#line 276 "parser.y"
            { free(((*yyvaluep).sval)); }
#line 1612 "parser.tab.c"
        break;

    case YYSYMBOL_nombre_func: /* nombre_func  */
#line 276 "parser.y"
            { free(((*yyvaluep).sval)); }
#line 1618 "parser.tab.c"
        break;

    case YYSYMBOL_lista_args_opt: /* lista_args_opt  */
#line 277 "parser.y"
            { free(((*yyvaluep).args)); }
#line 1624 "parser.tab.c"
        break;

    case YYSYMBOL_lista_args: /* lista_args  */
#line 277 "parser.y"
            { free(((*yyvaluep).args)); }
#line 1630 "parser.tab.c"
        break;

      default:
        break;
    }
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}


/* Lookahead token kind.  */
int yychar;

/* The semantic value of the lookahead symbol.  */
YYSTYPE yylval;
/* Location data for the lookahead symbol.  */
YYLTYPE yylloc
# if defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL
  = { 1, 1, 1, 1 }
# endif
;
/* Number of syntax errors so far.  */
int yynerrs;




/*----------.
| yyparse.  |
`----------*/

int
yyparse (void)
{
    yy_state_fast_t yystate = 0;
    /* Number of tokens to shift before error messages enabled.  */
    int yyerrstatus = 0;

    /* Refer to the stacks through separate pointers, to allow yyoverflow
       to reallocate them elsewhere.  */

    /* Their size.  */
    YYPTRDIFF_T yystacksize = YYINITDEPTH;

    /* The state stack: array, bottom, top.  */
    yy_state_t yyssa[YYINITDEPTH];
    yy_state_t *yyss = yyssa;
    yy_state_t *yyssp = yyss;

    /* The semantic value stack: array, bottom, top.  */
    YYSTYPE yyvsa[YYINITDEPTH];
    YYSTYPE *yyvs = yyvsa;
    YYSTYPE *yyvsp = yyvs;

    /* The location stack: array, bottom, top.  */
    YYLTYPE yylsa[YYINITDEPTH];
    YYLTYPE *yyls = yylsa;
    YYLTYPE *yylsp = yyls;

  int yyn;
  /* The return value of yyparse.  */
  int yyresult;
  /* Lookahead symbol kind.  */
  yysymbol_kind_t yytoken = YYSYMBOL_YYEMPTY;
  /* The variables used to return semantic value and location from the
     action routines.  */
  YYSTYPE yyval;
  YYLTYPE yyloc;

  /* The locations where the error started and ended.  */
  YYLTYPE yyerror_range[3];

  /* Buffer for error messages, and its allocated size.  */
  char yymsgbuf[128];
  char *yymsg = yymsgbuf;
  YYPTRDIFF_T yymsg_alloc = sizeof yymsgbuf;

#define YYPOPSTACK(N)   (yyvsp -= (N), yyssp -= (N), yylsp -= (N))

  /* The number of symbols on the RHS of the reduced rule.
     Keep to zero when no symbol should be popped.  */
  int yylen = 0;

  YYDPRINTF ((stderr, "Starting parse\n"));

  yychar = YYEMPTY; /* Cause a token to be read.  */

  yylsp[0] = yylloc;
  goto yysetstate;


/*------------------------------------------------------------.
| yynewstate -- push a new state, which is found in yystate.  |
`------------------------------------------------------------*/
yynewstate:
  /* In all cases, when you get here, the value and location stacks
     have just been pushed.  So pushing a state here evens the stacks.  */
  yyssp++;


/*--------------------------------------------------------------------.
| yysetstate -- set current state (the top of the stack) to yystate.  |
`--------------------------------------------------------------------*/
yysetstate:
  YYDPRINTF ((stderr, "Entering state %d\n", yystate));
  YY_ASSERT (0 <= yystate && yystate < YYNSTATES);
  YY_IGNORE_USELESS_CAST_BEGIN
  *yyssp = YY_CAST (yy_state_t, yystate);
  YY_IGNORE_USELESS_CAST_END
  YY_STACK_PRINT (yyss, yyssp);

  if (yyss + yystacksize - 1 <= yyssp)
#if !defined yyoverflow && !defined YYSTACK_RELOCATE
    YYNOMEM;
#else
    {
      /* Get the current used size of the three stacks, in elements.  */
      YYPTRDIFF_T yysize = yyssp - yyss + 1;

# if defined yyoverflow
      {
        /* Give user a chance to reallocate the stack.  Use copies of
           these so that the &'s don't force the real ones into
           memory.  */
        yy_state_t *yyss1 = yyss;
        YYSTYPE *yyvs1 = yyvs;
        YYLTYPE *yyls1 = yyls;

        /* Each stack pointer address is followed by the size of the
           data in use in that stack, in bytes.  This used to be a
           conditional around just the two extra args, but that might
           be undefined if yyoverflow is a macro.  */
        yyoverflow (YY_("memory exhausted"),
                    &yyss1, yysize * YYSIZEOF (*yyssp),
                    &yyvs1, yysize * YYSIZEOF (*yyvsp),
                    &yyls1, yysize * YYSIZEOF (*yylsp),
                    &yystacksize);
        yyss = yyss1;
        yyvs = yyvs1;
        yyls = yyls1;
      }
# else /* defined YYSTACK_RELOCATE */
      /* Extend the stack our own way.  */
      if (YYMAXDEPTH <= yystacksize)
        YYNOMEM;
      yystacksize *= 2;
      if (YYMAXDEPTH < yystacksize)
        yystacksize = YYMAXDEPTH;

      {
        yy_state_t *yyss1 = yyss;
        union yyalloc *yyptr =
          YY_CAST (union yyalloc *,
                   YYSTACK_ALLOC (YY_CAST (YYSIZE_T, YYSTACK_BYTES (yystacksize))));
        if (! yyptr)
          YYNOMEM;
        YYSTACK_RELOCATE (yyss_alloc, yyss);
        YYSTACK_RELOCATE (yyvs_alloc, yyvs);
        YYSTACK_RELOCATE (yyls_alloc, yyls);
#  undef YYSTACK_RELOCATE
        if (yyss1 != yyssa)
          YYSTACK_FREE (yyss1);
      }
# endif

      yyssp = yyss + yysize - 1;
      yyvsp = yyvs + yysize - 1;
      yylsp = yyls + yysize - 1;

      YY_IGNORE_USELESS_CAST_BEGIN
      YYDPRINTF ((stderr, "Stack size increased to %ld\n",
                  YY_CAST (long, yystacksize)));
      YY_IGNORE_USELESS_CAST_END

      if (yyss + yystacksize - 1 <= yyssp)
        YYABORT;
    }
#endif /* !defined yyoverflow && !defined YYSTACK_RELOCATE */


  if (yystate == YYFINAL)
    YYACCEPT;

  goto yybackup;


/*-----------.
| yybackup.  |
`-----------*/
yybackup:
  /* Do appropriate processing given the current state.  Read a
     lookahead token if we need one and don't already have one.  */

  /* First try to decide what to do without reference to lookahead token.  */
  yyn = yypact[yystate];
  if (yypact_value_is_default (yyn))
    goto yydefault;

  /* Not known => get a lookahead token if don't already have one.  */

  /* YYCHAR is either empty, or end-of-input, or a valid lookahead.  */
  if (yychar == YYEMPTY)
    {
      YYDPRINTF ((stderr, "Reading a token\n"));
      yychar = yylex ();
    }

  if (yychar <= YYEOF)
    {
      yychar = YYEOF;
      yytoken = YYSYMBOL_YYEOF;
      YYDPRINTF ((stderr, "Now at end of input.\n"));
    }
  else if (yychar == YYerror)
    {
      /* The scanner already issued an error message, process directly
         to error recovery.  But do not keep the error token as
         lookahead, it is too special and may lead us to an endless
         loop in error recovery. */
      yychar = YYUNDEF;
      yytoken = YYSYMBOL_YYerror;
      yyerror_range[1] = yylloc;
      goto yyerrlab1;
    }
  else
    {
      yytoken = YYTRANSLATE (yychar);
      YY_SYMBOL_PRINT ("Next token is", yytoken, &yylval, &yylloc);
    }

  /* If the proper action on seeing token YYTOKEN is to reduce or to
     detect an error, take that action.  */
  yyn += yytoken;
  if (yyn < 0 || YYLAST < yyn || yycheck[yyn] != yytoken)
    goto yydefault;
  yyn = yytable[yyn];
  if (yyn <= 0)
    {
      if (yytable_value_is_error (yyn))
        goto yyerrlab;
      yyn = -yyn;
      goto yyreduce;
    }

  /* Count tokens shifted since error; after three, turn off error
     status.  */
  if (yyerrstatus)
    yyerrstatus--;

  /* Shift the lookahead token.  */
  YY_SYMBOL_PRINT ("Shifting", yytoken, &yylval, &yylloc);
  yystate = yyn;
  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  *++yyvsp = yylval;
  YY_IGNORE_MAYBE_UNINITIALIZED_END
  *++yylsp = yylloc;

  /* Discard the shifted token.  */
  yychar = YYEMPTY;
  goto yynewstate;


/*-----------------------------------------------------------.
| yydefault -- do the default action for the current state.  |
`-----------------------------------------------------------*/
yydefault:
  yyn = yydefact[yystate];
  if (yyn == 0)
    goto yyerrlab;
  goto yyreduce;


/*-----------------------------.
| yyreduce -- do a reduction.  |
`-----------------------------*/
yyreduce:
  /* yyn is the number of a rule to reduce with.  */
  yylen = yyr2[yyn];

  /* If YYLEN is nonzero, implement the default value of the action:
     '$$ = $1'.

     Otherwise, the following line sets YYVAL to garbage.
     This behavior is undocumented and Bison
     users should not rely upon it.  Assigning to YYVAL
     unconditionally makes the parser a bit smaller, and it avoids a
     GCC warning that YYVAL may be used uninitialized.  */
  yyval = yyvsp[1-yylen];

  /* Default location. */
  YYLLOC_DEFAULT (yyloc, (yylsp - yylen), yylen);
  yyerror_range[1] = yyloc;
  YY_REDUCE_PRINT (yyn);
  switch (yyn)
    {
  case 2: /* programa: lista_global  */
#line 297 "parser.y"
        {
            if (!hay_main && errores_lexicos == 0 && errores_sintacticos == 0)
                error_sem_global("no se encontró la función 'main'.");
        }
#line 1931 "parser.tab.c"
    break;

  case 9: /* elemento_global: error ';'  */
#line 314 "parser.y"
                  { yyerrok; cond_ctx = NULL; }
#line 1937 "parser.tab.c"
    break;

  case 10: /* elemento_global: error '}'  */
#line 315 "parser.y"
                  { yyerrok; cond_ctx = NULL; }
#line 1943 "parser.tab.c"
    break;

  case 11: /* directiva_include: "#include" "libreria"  */
#line 323 "parser.y"
        { incluir_libreria((yyvsp[0].sval), (yylsp[0]).first_line); free((yyvsp[0].sval)); }
#line 1949 "parser.tab.c"
    break;

  case 12: /* directiva_define: "#define" "identificador" literal_num  */
#line 328 "parser.y"
        { declarar_macro((yyvsp[-1].sval), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line); free((yyvsp[-1].sval)); }
#line 1955 "parser.tab.c"
    break;

  case 13: /* literal_num: "constante entera"  */
#line 332 "parser.y"
                        { (yyval.ival) = T_INT; }
#line 1961 "parser.tab.c"
    break;

  case 14: /* literal_num: "constante flotante"  */
#line 333 "parser.y"
                        { (yyval.ival) = T_DOUBLE; }
#line 1967 "parser.tab.c"
    break;

  case 15: /* literal_num: '-' "constante entera"  */
#line 334 "parser.y"
                        { (yyval.ival) = T_INT; }
#line 1973 "parser.tab.c"
    break;

  case 16: /* literal_num: '-' "constante flotante"  */
#line 335 "parser.y"
                        { (yyval.ival) = T_DOUBLE; }
#line 1979 "parser.tab.c"
    break;

  case 17: /* tipo: "int"  */
#line 342 "parser.y"
                { (yyval.ival) = T_INT; }
#line 1985 "parser.tab.c"
    break;

  case 18: /* tipo: "double"  */
#line 343 "parser.y"
                { (yyval.ival) = T_DOUBLE; }
#line 1991 "parser.tab.c"
    break;

  case 19: /* decl_const: "const" tipo "identificador" '=' expr ';'  */
#line 348 "parser.y"
        { declarar((yyvsp[-3].sval), C_CONST, (Tipo)(yyvsp[-4].ival), (yylsp[-3]).first_line, (Tipo)(yyvsp[-1].ival)); free((yyvsp[-3].sval)); }
#line 1997 "parser.tab.c"
    break;

  case 20: /* decl_const: "const" tipo "identificador" '=' error ';'  */
#line 350 "parser.y"
        { declarar((yyvsp[-3].sval), C_CONST, (Tipo)(yyvsp[-4].ival), (yylsp[-3]).first_line, T_ERR); free((yyvsp[-3].sval)); yyerrok; }
#line 2003 "parser.tab.c"
    break;

  case 21: /* decl_var: tipo "identificador" ';'  */
#line 355 "parser.y"
        { declarar((yyvsp[-1].sval), C_VAR, (Tipo)(yyvsp[-2].ival), (yylsp[-1]).first_line, T_ERR); free((yyvsp[-1].sval)); }
#line 2009 "parser.tab.c"
    break;

  case 22: /* decl_var: tipo "identificador" '=' expr ';'  */
#line 357 "parser.y"
        { declarar((yyvsp[-3].sval), C_VAR, (Tipo)(yyvsp[-4].ival), (yylsp[-3]).first_line, (Tipo)(yyvsp[-1].ival)); free((yyvsp[-3].sval)); }
#line 2015 "parser.tab.c"
    break;

  case 23: /* decl_var: tipo "identificador" '=' error ';'  */
#line 359 "parser.y"
        { declarar((yyvsp[-3].sval), C_VAR, (Tipo)(yyvsp[-4].ival), (yylsp[-3]).first_line, T_ERR); free((yyvsp[-3].sval)); yyerrok; }
#line 2021 "parser.tab.c"
    break;

  case 24: /* nombre_func: "identificador"  */
#line 366 "parser.y"
            { (yyval.sval) = (yyvsp[0].sval); }
#line 2027 "parser.tab.c"
    break;

  case 25: /* nombre_func: "main"  */
#line 367 "parser.y"
            { (yyval.sval) = (yyvsp[0].sval); }
#line 2033 "parser.tab.c"
    break;

  case 26: /* $@1: %empty  */
#line 371 "parser.y"
                           { p_count = 0; }
#line 2039 "parser.tab.c"
    break;

  case 27: /* encabezado: tipo nombre_func '(' $@1 lista_params_opt ')'  */
#line 372 "parser.y"
        { iniciar_funcion((Tipo)(yyvsp[-5].ival), (yyvsp[-4].sval), (yylsp[-4]).first_line); free((yyvsp[-4].sval)); }
#line 2045 "parser.tab.c"
    break;

  case 28: /* encabezado: tipo nombre_func '(' error ')'  */
#line 374 "parser.y"
        {
            Simbolo *f;
            yyerrok; p_count = 0;
            iniciar_funcion((Tipo)(yyvsp[-4].ival), (yyvsp[-3].sval), (yylsp[-3]).first_line);
            f = ts_lookup((yyvsp[-3].sval));
            if (f && f->clase == C_FUNC) f->aridad = -2;   /* aridad desconocida */
            sintaxis_rota = 1;                              /* los parámetros se perdieron */
            free((yyvsp[-3].sval));
        }
#line 2059 "parser.tab.c"
    break;

  case 29: /* def_funcion: encabezado '{' lista_sent '}'  */
#line 387 "parser.y"
        { ts_pop_scope(); cur_ret = T_VOID; cur_func[0] = '\0'; }
#line 2065 "parser.tab.c"
    break;

  case 34: /* param: tipo "identificador"  */
#line 401 "parser.y"
                { agregar_param((Tipo)(yyvsp[-1].ival), (yyvsp[0].sval), (yylsp[0]).first_line); }
#line 2071 "parser.tab.c"
    break;

  case 39: /* sentencia: "identificador" '=' expr ';'  */
#line 416 "parser.y"
        { asignar((yyvsp[-3].sval), (Tipo)(yyvsp[-1].ival), (yylsp[-3]).first_line); free((yyvsp[-3].sval)); }
#line 2077 "parser.tab.c"
    break;

  case 44: /* sentencia: "return" expr ';'  */
#line 422 "parser.y"
        { verificar_return((Tipo)(yyvsp[-1].ival), (yylsp[-2]).first_line); }
#line 2083 "parser.tab.c"
    break;

  case 45: /* sentencia: "return" ';'  */
#line 424 "parser.y"
        { error_sem((yylsp[-1]).first_line, "la función '%s' debe retornar un valor de tipo '%s'.",
                    cur_func, tipo_str(cur_ret)); }
#line 2090 "parser.tab.c"
    break;

  case 47: /* sentencia: error ';'  */
#line 428 "parser.y"
        { yyerrok; cond_ctx = NULL; }
#line 2096 "parser.tab.c"
    break;

  case 48: /* $@2: %empty  */
#line 432 "parser.y"
          { abrir_bloque(); }
#line 2102 "parser.tab.c"
    break;

  case 49: /* bloque: '{' $@2 lista_sent '}'  */
#line 433 "parser.y"
        { ts_pop_scope(); }
#line 2108 "parser.tab.c"
    break;

  case 52: /* $@3: %empty  */
#line 443 "parser.y"
          { cond_ctx = "if"; }
#line 2114 "parser.tab.c"
    break;

  case 53: /* $@4: %empty  */
#line 443 "parser.y"
                                    { fin_condicion((Tipo)(yyvsp[0].ival), "if", (yylsp[0]).first_line); }
#line 2120 "parser.tab.c"
    break;

  case 55: /* cond_if: '(' error ')'  */
#line 445 "parser.y"
        { yyerrok; cond_ctx = NULL; }
#line 2126 "parser.tab.c"
    break;

  case 57: /* $@5: %empty  */
#line 454 "parser.y"
          { cond_ctx = "while"; }
#line 2132 "parser.tab.c"
    break;

  case 58: /* $@6: %empty  */
#line 454 "parser.y"
                                       { fin_condicion((Tipo)(yyvsp[0].ival), "while", (yylsp[0]).first_line); }
#line 2138 "parser.tab.c"
    break;

  case 60: /* cond_while: '(' error ')'  */
#line 456 "parser.y"
        { yyerrok; cond_ctx = NULL; }
#line 2144 "parser.tab.c"
    break;

  case 61: /* expr: expr "||" expr  */
#line 463 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "||"); }
#line 2150 "parser.tab.c"
    break;

  case 62: /* expr: expr "&&" expr  */
#line 464 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "&&"); }
#line 2156 "parser.tab.c"
    break;

  case 63: /* expr: expr "==" expr  */
#line 465 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "=="); }
#line 2162 "parser.tab.c"
    break;

  case 64: /* expr: expr "!=" expr  */
#line 466 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "!="); }
#line 2168 "parser.tab.c"
    break;

  case 65: /* expr: expr '<' expr  */
#line 467 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "<"); }
#line 2174 "parser.tab.c"
    break;

  case 66: /* expr: expr '>' expr  */
#line 468 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, ">"); }
#line 2180 "parser.tab.c"
    break;

  case 67: /* expr: expr "<=" expr  */
#line 469 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "<="); }
#line 2186 "parser.tab.c"
    break;

  case 68: /* expr: expr ">=" expr  */
#line 470 "parser.y"
                        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, ">="); }
#line 2192 "parser.tab.c"
    break;

  case 69: /* expr: expr '+' expr  */
#line 471 "parser.y"
                        { (yyval.ival) = tipo_aritmetico((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "+"); }
#line 2198 "parser.tab.c"
    break;

  case 70: /* expr: expr '-' expr  */
#line 472 "parser.y"
                        { (yyval.ival) = tipo_aritmetico((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "-"); }
#line 2204 "parser.tab.c"
    break;

  case 71: /* expr: expr '*' expr  */
#line 473 "parser.y"
                        { (yyval.ival) = tipo_aritmetico((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "*"); }
#line 2210 "parser.tab.c"
    break;

  case 72: /* expr: expr '/' expr  */
#line 474 "parser.y"
                        { (yyval.ival) = tipo_aritmetico((Tipo)(yyvsp[-2].ival), (Tipo)(yyvsp[0].ival), (yylsp[-1]).first_line, "/"); }
#line 2216 "parser.tab.c"
    break;

  case 73: /* expr: '!' expr  */
#line 476 "parser.y"
        { (yyval.ival) = tipo_booleano((Tipo)(yyvsp[0].ival), T_INT, (yylsp[-1]).first_line, "!"); }
#line 2222 "parser.tab.c"
    break;

  case 74: /* expr: '-' expr  */
#line 478 "parser.y"
        { (yyval.ival) = tipo_aritmetico((Tipo)(yyvsp[0].ival), T_INT, (yylsp[-1]).first_line, "-"); }
#line 2228 "parser.tab.c"
    break;

  case 75: /* expr: '(' expr ')'  */
#line 479 "parser.y"
                        { (yyval.ival) = (yyvsp[-1].ival); }
#line 2234 "parser.tab.c"
    break;

  case 76: /* expr: "constante entera"  */
#line 480 "parser.y"
                        { (yyval.ival) = T_INT; }
#line 2240 "parser.tab.c"
    break;

  case 77: /* expr: "constante flotante"  */
#line 481 "parser.y"
                        { (yyval.ival) = T_DOUBLE; }
#line 2246 "parser.tab.c"
    break;

  case 78: /* expr: "cadena"  */
#line 482 "parser.y"
                        { (yyval.ival) = T_STR; }
#line 2252 "parser.tab.c"
    break;

  case 79: /* expr: "identificador"  */
#line 484 "parser.y"
        { (yyval.ival) = tipo_variable((yyvsp[0].sval), (yylsp[0]).first_line); free((yyvsp[0].sval)); }
#line 2258 "parser.tab.c"
    break;

  case 80: /* expr: "identificador" '(' lista_args_opt ')'  */
#line 486 "parser.y"
        { (yyval.ival) = verificar_llamada((yyvsp[-3].sval), (yyvsp[-1].args), (yylsp[-3]).first_line); free((yyvsp[-3].sval)); free((yyvsp[-1].args)); }
#line 2264 "parser.tab.c"
    break;

  case 81: /* lista_args_opt: %empty  */
#line 490 "parser.y"
                        { (yyval.args) = arglist_nueva(); }
#line 2270 "parser.tab.c"
    break;

  case 82: /* lista_args_opt: lista_args  */
#line 491 "parser.y"
                        { (yyval.args) = (yyvsp[0].args); }
#line 2276 "parser.tab.c"
    break;

  case 83: /* lista_args: expr  */
#line 495 "parser.y"
                        { (yyval.args) = arglist_nueva(); arglist_agregar((yyval.args), (Tipo)(yyvsp[0].ival)); }
#line 2282 "parser.tab.c"
    break;

  case 84: /* lista_args: lista_args ',' expr  */
#line 497 "parser.y"
                        { arglist_agregar((yyvsp[-2].args), (Tipo)(yyvsp[0].ival)); (yyval.args) = (yyvsp[-2].args); }
#line 2288 "parser.tab.c"
    break;


#line 2292 "parser.tab.c"

      default: break;
    }
  /* User semantic actions sometimes alter yychar, and that requires
     that yytoken be updated with the new translation.  We take the
     approach of translating immediately before every use of yytoken.
     One alternative is translating here after every semantic action,
     but that translation would be missed if the semantic action invokes
     YYABORT, YYACCEPT, or YYERROR immediately after altering yychar or
     if it invokes YYBACKUP.  In the case of YYABORT or YYACCEPT, an
     incorrect destructor might then be invoked immediately.  In the
     case of YYERROR or YYBACKUP, subsequent parser actions might lead
     to an incorrect destructor call or verbose syntax error message
     before the lookahead is translated.  */
  YY_SYMBOL_PRINT ("-> $$ =", YY_CAST (yysymbol_kind_t, yyr1[yyn]), &yyval, &yyloc);

  YYPOPSTACK (yylen);
  yylen = 0;

  *++yyvsp = yyval;
  *++yylsp = yyloc;

  /* Now 'shift' the result of the reduction.  Determine what state
     that goes to, based on the state we popped back to and the rule
     number reduced by.  */
  {
    const int yylhs = yyr1[yyn] - YYNTOKENS;
    const int yyi = yypgoto[yylhs] + *yyssp;
    yystate = (0 <= yyi && yyi <= YYLAST && yycheck[yyi] == *yyssp
               ? yytable[yyi]
               : yydefgoto[yylhs]);
  }

  goto yynewstate;


/*--------------------------------------.
| yyerrlab -- here on detecting error.  |
`--------------------------------------*/
yyerrlab:
  /* Make sure we have latest lookahead translation.  See comments at
     user semantic actions for why this is necessary.  */
  yytoken = yychar == YYEMPTY ? YYSYMBOL_YYEMPTY : YYTRANSLATE (yychar);
  /* If not already recovering from an error, report this error.  */
  if (!yyerrstatus)
    {
      ++yynerrs;
      {
        yypcontext_t yyctx
          = {yyssp, yytoken, &yylloc};
        char const *yymsgp = YY_("syntax error");
        int yysyntax_error_status;
        yysyntax_error_status = yysyntax_error (&yymsg_alloc, &yymsg, &yyctx);
        if (yysyntax_error_status == 0)
          yymsgp = yymsg;
        else if (yysyntax_error_status == -1)
          {
            if (yymsg != yymsgbuf)
              YYSTACK_FREE (yymsg);
            yymsg = YY_CAST (char *,
                             YYSTACK_ALLOC (YY_CAST (YYSIZE_T, yymsg_alloc)));
            if (yymsg)
              {
                yysyntax_error_status
                  = yysyntax_error (&yymsg_alloc, &yymsg, &yyctx);
                yymsgp = yymsg;
              }
            else
              {
                yymsg = yymsgbuf;
                yymsg_alloc = sizeof yymsgbuf;
                yysyntax_error_status = YYENOMEM;
              }
          }
        yyerror (yymsgp);
        if (yysyntax_error_status == YYENOMEM)
          YYNOMEM;
      }
    }

  yyerror_range[1] = yylloc;
  if (yyerrstatus == 3)
    {
      /* If just tried and failed to reuse lookahead token after an
         error, discard it.  */

      if (yychar <= YYEOF)
        {
          /* Return failure if at end of input.  */
          if (yychar == YYEOF)
            YYABORT;
        }
      else
        {
          yydestruct ("Error: discarding",
                      yytoken, &yylval, &yylloc);
          yychar = YYEMPTY;
        }
    }

  /* Else will try to reuse lookahead token after shifting the error
     token.  */
  goto yyerrlab1;


/*---------------------------------------------------.
| yyerrorlab -- error raised explicitly by YYERROR.  |
`---------------------------------------------------*/
yyerrorlab:
  /* Pacify compilers when the user code never invokes YYERROR and the
     label yyerrorlab therefore never appears in user code.  */
  if (0)
    YYERROR;
  ++yynerrs;

  /* Do not reclaim the symbols of the rule whose action triggered
     this YYERROR.  */
  YYPOPSTACK (yylen);
  yylen = 0;
  YY_STACK_PRINT (yyss, yyssp);
  yystate = *yyssp;
  goto yyerrlab1;


/*-------------------------------------------------------------.
| yyerrlab1 -- common code for both syntax error and YYERROR.  |
`-------------------------------------------------------------*/
yyerrlab1:
  yyerrstatus = 3;      /* Each real token shifted decrements this.  */

  /* Pop stack until we find a state that shifts the error token.  */
  for (;;)
    {
      yyn = yypact[yystate];
      if (!yypact_value_is_default (yyn))
        {
          yyn += YYSYMBOL_YYerror;
          if (0 <= yyn && yyn <= YYLAST && yycheck[yyn] == YYSYMBOL_YYerror)
            {
              yyn = yytable[yyn];
              if (0 < yyn)
                break;
            }
        }

      /* Pop the current state because it cannot handle the error token.  */
      if (yyssp == yyss)
        YYABORT;

      yyerror_range[1] = *yylsp;
      yydestruct ("Error: popping",
                  YY_ACCESSING_SYMBOL (yystate), yyvsp, yylsp);
      YYPOPSTACK (1);
      yystate = *yyssp;
      YY_STACK_PRINT (yyss, yyssp);
    }

  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  *++yyvsp = yylval;
  YY_IGNORE_MAYBE_UNINITIALIZED_END

  yyerror_range[2] = yylloc;
  ++yylsp;
  YYLLOC_DEFAULT (*yylsp, yyerror_range, 2);

  /* Shift the error token.  */
  YY_SYMBOL_PRINT ("Shifting", YY_ACCESSING_SYMBOL (yyn), yyvsp, yylsp);

  yystate = yyn;
  goto yynewstate;


/*-------------------------------------.
| yyacceptlab -- YYACCEPT comes here.  |
`-------------------------------------*/
yyacceptlab:
  yyresult = 0;
  goto yyreturnlab;


/*-----------------------------------.
| yyabortlab -- YYABORT comes here.  |
`-----------------------------------*/
yyabortlab:
  yyresult = 1;
  goto yyreturnlab;


/*-----------------------------------------------------------.
| yyexhaustedlab -- YYNOMEM (memory exhaustion) comes here.  |
`-----------------------------------------------------------*/
yyexhaustedlab:
  yyerror (YY_("memory exhausted"));
  yyresult = 2;
  goto yyreturnlab;


/*----------------------------------------------------------.
| yyreturnlab -- parsing is finished, clean up and return.  |
`----------------------------------------------------------*/
yyreturnlab:
  if (yychar != YYEMPTY)
    {
      /* Make sure we have latest lookahead translation.  See comments at
         user semantic actions for why this is necessary.  */
      yytoken = YYTRANSLATE (yychar);
      yydestruct ("Cleanup: discarding lookahead",
                  yytoken, &yylval, &yylloc);
    }
  /* Do not reclaim the symbols of the rule whose action triggered
     this YYABORT or YYACCEPT.  */
  YYPOPSTACK (yylen);
  YY_STACK_PRINT (yyss, yyssp);
  while (yyssp != yyss)
    {
      yydestruct ("Cleanup: popping",
                  YY_ACCESSING_SYMBOL (+*yyssp), yyvsp, yylsp);
      YYPOPSTACK (1);
    }
#ifndef yyoverflow
  if (yyss != yyssa)
    YYSTACK_FREE (yyss);
#endif
  if (yymsg != yymsgbuf)
    YYSTACK_FREE (yymsg);
  return yyresult;
}

#line 500 "parser.y"


/* ======================================================================
 *  Mensajes de error sintáctico en español
 * ====================================================================== */
static char *reemplazar(const char *s, const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b), cnt = 0;
    const char *p;
    char *res, *w;
    for (p = s; (p = strstr(p, a)) != NULL; p += la) cnt++;
    res = malloc(strlen(s) + cnt * (lb > la ? lb - la : 0) + 1);
    w = res;
    while (*s) {
        if (strncmp(s, a, la) == 0) { memcpy(w, b, lb); w += lb; s += la; }
        else *w++ = *s++;
    }
    *w = '\0';
    return res;
}

void yyerror(const char *msg) {
    char *t1 = reemplazar(msg, "syntax error, unexpected ", "token inesperado ");
    char *t2 = reemplazar(t1, "syntax error", "error de sintaxis");
    char *t3 = reemplazar(t2, ", expecting ", ", se esperaba ");
    char *t4 = reemplazar(t3, " or ", " o ");
    char *t5 = reemplazar(t4, "end of file", "fin de archivo");
    error_sin(yylloc.first_line, "%s", t5);
    sintaxis_rota = 1;
    free(t1); free(t2); free(t3); free(t4); free(t5);
}

/* ======================================================================
 *  main: abre el archivo, analiza, imprime tabla de símbolos y resumen
 * ====================================================================== */
int main(int argc, char **argv) {
    int total;

    if (argc > 1) {
        yyin = fopen(argv[1], "r");
        if (!yyin) { perror(argv[1]); return 2; }
        printf("=== SlimC Analyzer: %s ===\n", argv[1]);
    } else {
        printf("=== SlimC Analyzer: entrada estándar ===\n\n");
    }

    ts_init();
    yyparse();

    printf("\n=== TABLA DE SÍMBOLOS ===\n");
    ts_print();

    total = errores_lexicos + errores_sintacticos + errores_semanticos;
    printf("\n=== RESUMEN ===\n");
    printf("Errores léxicos:     %d\n", errores_lexicos);
    printf("Errores sintácticos: %d\n", errores_sintacticos);
    printf("Errores semánticos:  %d\n", errores_semanticos);
    printf("Total de errores:    %d\n\n", total);

    if (total == 0) printf("Resultado: ACCEPT - el programa es correcto.\n");
    else            printf("Resultado: REJECT - se encontraron %d error(es).\n", total);

    if (yyin && yyin != stdin) fclose(yyin);
    return total == 0 ? 0 : 1;
}
