/* expr.c -- arithmetic expression evaluation. */

/* Copyright (C) 1990, 1991 Free Software Foundation, Inc.

   This file is part of GNU Bash, the Bourne Again SHell.

   Bash is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 1, or (at your option)
   any later version.

   Bash is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with Bash; see the file COPYING.  If not, write to the Free
   Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA. */

/* Adaptation 65C02 du 15 décembre 2026, Bash 1.14.7, expr.c.
 * Évaluateur numérique autonome. Lecteur décimal, sorties et bornes
 * spécifiques à BSD65. Aucun accès aux variables du processus parent. */
#include "io.h"
#define EQEQ	1	/* "==" */
#define NEQ	2	/* "!=" */
#define LEQ	3	/* "<=" */
#define GEQ	4	/* ">=" */
#define STR	5	/* string */
#define NUM	6	/* number */
#define LAND	7	/* "&&" Logical AND */
#define LOR	8	/* "||" Logical OR */
#define LSH	9	/* "<<" Left SHift */
#define RSH    10	/* ">>" Right SHift */
#define OP_ASSIGN 11	/* op= expassign as in Posix.2 */
#define EQ	'='
#define GT	'>'
#define LT	'<'
#define PLUS	'+'
#define MINUS	'-'
#define MUL	'*'
#define DIV	'/'
#define MOD	'%'
#define NOT	'!'
#define LPAR	'('
#define RPAR	')'
#define BAND	'&'	/* Bitwise AND */
#define BOR	'|'	/* Either Bitwise OR, or what Chet is. */
#define BXOR	'^'	/* Bitwise eXclusive OR. */
#define BNOT	'~'	/* Bitwise NOT; Two's complement. */
static long explor(void);
static long expland(void);
static long expbor(void);
static long expbxor(void);
static long expband(void);
static long exp5(void);
static long exp4(void);
static long expshift(void);
static long exp3(void);
static long exp2(void);
static long exp1(void);
static long exp0(void);

static char *cursor;
static u8 curtok,depth;
static long tokval;
#define evalerror error
static void readtok(void) {
    static const char pairs[]="==!=<=>=&&||<<>>";
    static const u8 tokens[]={EQEQ,NEQ,LEQ,GEQ,LAND,LOR,LSH,RSH};
    u8 i;
    while(*cursor==' '||*cursor==9)cursor++;
    curtok=*cursor;
    if(!curtok)return;
    if(curtok>='0'&&curtok<='9'){
        tokval=0;
        while(*cursor>='0'&&*cursor<='9')tokval=10*tokval+(*cursor++-'0');
        curtok=NUM;return;
    }
    for(i=0;i<8;i++)if(!strncmp(cursor,pairs+2*i,2)){
        curtok=tokens[i];cursor+=2;return;
    }
    cursor++;
}
static long
explor ()
{
  long val1, val2;

  val1 = expland ();

  while (curtok == LOR)
    {
      readtok ();
      val2 = expland ();
      val1 = val1 || val2;
    }

  return (val1);
}

/* Logical AND. */
static long
expland ()
{
  long val1, val2;

  val1 = expbor ();

  while (curtok == LAND)
    {
      readtok ();
      val2 = expbor ();
      val1 = val1 && val2;
    }

  return (val1);
}

/* Bitwise OR. */
static long
expbor ()
{
  long val1, val2;

  val1 = expbxor ();

  while (curtok == BOR)
    {
      readtok ();
      val2 = expbxor ();
      val1 = val1 | val2;
    }

  return (val1);
}

/* Bitwise XOR. */
static long
expbxor ()
{
  long val1, val2;

  val1 = expband ();

  while (curtok == BXOR)
    {
      readtok ();
      val2 = expband ();
      val1 = val1 ^ val2;
    }

  return (val1);
}

/* Bitwise AND. */
static long
expband ()
{
  long val1, val2;

  val1 = exp5 ();

  while (curtok == BAND)
    {
      readtok ();
      val2 = exp5 ();
      val1 = val1 & val2;
    }

  return (val1);
}

static long
exp5 ()
{
  long val1, val2;

  val1 = exp4 ();

  while ((curtok == EQEQ) || (curtok == NEQ))
    {
      int op = curtok;

      readtok ();
      val2 = exp4 ();
      if (op == EQEQ)
	val1 = (val1 == val2);
      else if (op == NEQ)
	val1 = (val1 != val2);
    }
  return (val1);
}

static long
exp4 ()
{
  long val1, val2;

  val1 = expshift ();
  while ((curtok == LEQ) ||
	 (curtok == GEQ) ||
	 (curtok == LT) ||
	 (curtok == GT))
    {
      int op = curtok;

      readtok ();
      val2 = expshift ();

      if (op == LEQ)
	val1 = val1 <= val2;
      else if (op == GEQ)
	val1 = val1 >= val2;
      else if (op == LT)
	val1 = val1 < val2;
      else if (op == GT)
	val1 = val1 > val2;
    }
  return (val1);
}

/* Left and right shifts. */
static long
expshift ()
{
  long val1, val2;

  val1 = exp3 ();

  while ((curtok == LSH) || (curtok == RSH))
    {
      int op = curtok;

      readtok ();
      val2 = exp3 ();

      if (op == LSH)
	val1 = val1 << val2;
      else
	val1 = val1 >> val2;
    }

  return (val1);
}

static long
exp3 ()
{
  long val1, val2;

  val1 = exp2 ();

  while ((curtok == PLUS) || (curtok == MINUS))
    {
      int op = curtok;

      readtok ();
      val2 = exp2 ();

      if (op == PLUS)
	val1 += val2;
      else if (op == MINUS)
	val1 -= val2;
    }
  return (val1);
}

static long
exp2 ()
{
  long val1, val2;

  val1 = exp1 ();

  while ((curtok == MUL) ||
         (curtok == DIV) ||
         (curtok == MOD))
    {
      int op = curtok;

      readtok ();

      val2 = exp1 ();

      if (((op == DIV) || (op == MOD)) && (val2 == 0))
	evalerror ("division by 0");

      if (op == MUL)
        val1 *= val2;
      else if (op == DIV)
        val1 /= val2;
      else if (op == MOD)
        val1 %= val2;
    }
  return (val1);
}

static long
exp1 ()
{
  long val;

  if (curtok == NOT)
    {
      readtok ();
      val = !exp1 ();
    }
  else if (curtok == BNOT)
    {
      readtok ();
      val = ~exp1 ();
    }
  else
    val = exp0 ();

  return (val);
}

static long
exp0 ()
{
  long val = 0L;

  if (curtok == MINUS)
    {
      readtok ();
      val = - exp0 ();
    }
  else if (curtok == PLUS)
    {
      readtok ();
      val = exp0 ();
    }
  else if (curtok == LPAR)
    {
      readtok ();
      if (++depth>2) evalerror ("nesting");
      val=explor ();
      depth--;

      if (curtok != RPAR)
	evalerror ("missing `)'");

      /* Skip over closing paren. */
      readtok ();
    }
  else if ((curtok == NUM) || (curtok == STR))
    {
      val = tokval;
      readtok ();
    }
  else
    evalerror ("syntax error in expression");

  return (val);
}

int entry(void) {
    long result;
    /* Borner la récursion des opérateurs unaires sur la pile matérielle. */
    u8 unary=0;
    for(cursor=args;*cursor;cursor++) {
        if(strchr("+-!~",*cursor)&&++unary>12)error("UNARY LIMIT");
    }
    cursor=args;readtok();result=explor();
    if(curtok)error("EXTRA TOKEN");
    if(result<0)emit('-');
    number(result<0?0UL-(u32)result:(u32)result);emit(10);flush();
    return result==0;
}
