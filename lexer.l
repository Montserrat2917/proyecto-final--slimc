/* ======================================================================
 *  lexer.l  -  Analizador léxico de SlimC (Flex)
 * ====================================================================== */
%option noyywrap yylineno nounput noinput

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.tab.h"
#include "tabla_simbolos.h"

/* Antes de cada acción guardamos la línea del token en yylloc,
 * así el parser conoce la línea exacta de cada símbolo (@n.first_line). */
#define YY_USER_ACTION  yylloc.first_line = yylloc.last_line = yylineno; \
                        yylloc.first_column = yylloc.last_column = 0;

static int linea_comentario = 0;   /* línea donde empezó un comentario multilínea */
%}

/* Estados exclusivos */
%x COMMENT
%x INC

DIGITO   [0-9]
LETRA    [A-Za-z_]
EXP      [eE][+-]?{DIGITO}+

%%

 /* ---------------- Comentarios (no alteran yylineno) ---------------- */
"//".*                       { /* comentario de una línea: se ignora */ }
"/*"                         { linea_comentario = yylineno; BEGIN(COMMENT); }
<COMMENT>"*/"                { BEGIN(INITIAL); }
<COMMENT>[^*\n]+             { /* contenido del comentario */ }
<COMMENT>"*"                 { /* asterisco suelto */ }
<COMMENT>\n                  { /* yylineno se incrementa solo */ }
<COMMENT><<EOF>>             { error_lex(linea_comentario, "comentario '/*' sin cerrar");
                               BEGIN(INITIAL); yyterminate(); }

 /* ---------------- Directivas de preprocesador ---------------- */
"#include"                   { BEGIN(INC); return INCLUDE; }
<INC>[ \t\r]+                { /* espacios entre #include y la librería */ }
<INC>"<"[^>\n \t]+">"        { BEGIN(INITIAL); yylval.sval = strdup(yytext); return LIBNAME; }
<INC>\"[^"\n]+\"             { BEGIN(INITIAL); yylval.sval = strdup(yytext); return LIBNAME; }
<INC>\n                      { error_lex(yylineno - 1, "se esperaba <libreria.h> después de #include");
                               BEGIN(INITIAL); yylval.sval = strdup("<invalida>"); return LIBNAME; }
<INC>[^ \t\r\n][^\n]*        { error_lex(yylineno, "nombre de librería inválido después de #include: '%s'", yytext);
                               BEGIN(INITIAL); yylval.sval = strdup("<invalida>"); return LIBNAME; }

"#define"                    { return DEFINE; }
"#"{LETRA}*                  { error_lex(yylineno, "directiva de preprocesador no soportada '%s'", yytext); }

 /* ---------------- Palabras reservadas ---------------- */
"int"                        { return INT; }
"double"                     { return DOUBLE_T; }
"const"                      { return CONST; }
"main"                       { yylval.sval = strdup(yytext); return MAIN; }
"return"                     { return RETURN; }
"if"                         { return IF; }
"else"                       { return ELSE; }
"while"                      { return WHILE; }

 /* ---------------- Identificadores ---------------- */
{LETRA}({LETRA}|{DIGITO})*   { yylval.sval = strdup(yytext); return ID; }

 /* ---------------- Literales numéricos ---------------- */
 /* Flotantes primero: ante empate de longitud gana la regla más arriba */
{DIGITO}+"."{DIGITO}*{EXP}?  { yylval.dval = atof(yytext); return FLOAT_LIT; }
"."{DIGITO}+{EXP}?           { yylval.dval = atof(yytext); return FLOAT_LIT; }
{DIGITO}+{EXP}               { yylval.dval = atof(yytext); return FLOAT_LIT; }
{DIGITO}+                    { yylval.ival = atoi(yytext); return INT_LIT; }
{DIGITO}+{LETRA}({LETRA}|{DIGITO})* {
                               error_lex(yylineno, "número o identificador mal formado '%s'", yytext); }

 /* ---------------- Cadenas ---------------- */
\"([^"\\\n]|\\.)*\"          { return STRING_LIT; }
\"([^"\\\n]|\\.)*            { error_lex(yylineno, "cadena sin cerrar"); }

 /* ---------------- Operadores relacionales y lógicos ---------------- */
"=="                         { return EQ; }
"!="                         { return NE; }
"<="                         { return LE; }
">="                         { return GE; }
"&&"                         { return AND; }
"||"                         { return OR; }

 /* ---------------- Operadores y delimitadores de un carácter ---------------- */
[+\-*/=<>!(){};,]            { return yytext[0]; }

 /* ---------------- Espacios y saltos de línea ---------------- */
[ \t\r]+                     { /* ignorar */ }
\n                           { /* yylineno se actualiza automáticamente */ }

 /* ---------------- Cualquier otro carácter: error léxico ---------------- */
.                            { error_lex(yylineno, "carácter no reconocido '%s'", yytext); }

%%
