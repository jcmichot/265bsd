/* braces.c -- code for doing word expansion in curly braces. */

/* Copyright (C) 1987,1991 Free Software Foundation, Inc.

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
/* Adaptation 65C02. Les mots appartiennent au pool du shell résident.
 * Les accolades protégées sont déjà marquées par le lecteur lexical. */
#define SHELL 1
#define brace_whitespace(c) (!(c) || (c)==' ' || (c)==9 || (c)==10)
static int brace_gobbler(char *text,int *indx,int satisfy)
{
  register int i, c, quoted, level, pass_next;

  level = quoted = pass_next = 0;

  for (i = *indx; c = text[i]; i++)
    {
      if (pass_next)
	{
	  pass_next = 0;
	  continue;
	}

      /* A backslash escapes the next character.  This allows backslash to
	 escape the quote character in a double-quoted string. */
      if (c == '\\' && (quoted == 0 || quoted == '"' || quoted == '`'))
        {
          pass_next = 1;
          continue;
        }

      if (quoted)
	{
	  if (c == quoted)
	    quoted = 0;
	  continue;
	}

      if (c == '"' || c == '\'' || c == '`')
	{
	  quoted = c;
	  continue;
	}
      
      if (c == satisfy && !level && !quoted)
	{
	  /* We ignore an open brace surrounded by whitespace, and also
	     an open brace followed immediately by a close brace, that
	     was preceded with whitespace.  */
	  if (c == '{' &&
	      ((!i || brace_whitespace (text[i - 1])) &&
	       (brace_whitespace (text[i + 1]) || text[i + 1] == '}')))
	    continue;
#if defined (SHELL)
	  /* If this is being compiled as part of bash, ignore the `{'
	     in a `${}' construct */
	  if ((c != '{') || !i || (text[i - 1] != '$'))
#else /* !SHELL */
	  if ((c != '{') || !i)
#endif /* !SHELL */
	    break;
	}

      if (c == '{')
	level++;
      else if (c == '}' && level)
	level--;
    }

  *indx = i;
  return (c);
}
#undef SHELL

/* Insérer un mot en conservant les indices des opérateurs adjacents. */
static char *insert_word(u8 i,u16 len,u8 replace){
    int n=b->count-i;
    char *s=b->end;
    if(len>=b->limit-s||b->count>=94){bad=1;return 0;}
    if(!replace){
        memmove(words+i+1,words+i,n*sizeof(char*));
        memmove(types+i+1,types+i,n);
        types[++b->count]=0;
    }
    words[i]=s;types[i]=1;
    b->end+=len+1;s[len]=0;
    return s;
}
/* Variante itérative de brace_expand et expand_amble. Après insertion,
 * traiter chaque résultat à son tour pour former le produit cartésien. */
static void brace_expand(void){
    int start,stop,comma,part,n;
    char *s,*out;
    u8 i=0,k;
    while(i<b->count&&!bad){
        if(types[i]!=1){i++;continue;}
        s=words[i];start=0;
        if(!brace_gobbler(s,&start,'{')){i++;continue;}
        stop=part=start+1;
        if(!brace_gobbler(s,&stop,'}')){i++;continue;}
        s[stop]=0;comma=part;
        if(!brace_gobbler(s,&comma,',')){s[stop]='}';i++;continue;}
        k=i;
        for(;;){
            n=comma-part;
            out=insert_word(k,start+n+strlen(s+stop+1),k==i);
            if(!out)return;
            memcpy(out,s,start);
            memcpy(out+start,s+part,n);
            strcpy(out+start+n,s+stop+1);
            k++;
            if(comma>=stop)break;
            part=++comma;brace_gobbler(s,&comma,',');
        }
    }
}

/* alias.c de Bash utilise une table de hachage. Ici cinq emplacements
 * survivent au rechargement du binaire entre deux lignes interactives. */
static char *find_alias(char *name){
    u8 i;
    char *p;
    for(i=0;i<5;i++){
        p=b->aliases[i];
        if(*p&&!strcmp(p,name))return p;
    }
    return 0;
}
static void show_alias(char *name){
    api->print("alias ");api->print(name);api->print("='");
    api->print(name+strlen(name)+1);api->print("'\n");
}
static int alias_builtin(void){
    char *p,*name,*eq;
    u8 i,remove;
    if(!b->count||types[0]!=1)return 0;
    remove=!strcmp(words[0],"unalias");
    if(!remove&&strcmp(words[0],"alias"))return 0;
    if(b->count==1&&!remove){
        for(i=0;i<5;i++)if(*b->aliases[i])show_alias(b->aliases[i]);
        return 1;
    }
    if(b->count!=2||types[1]!=1)return -1;
    name=words[1];
    for(p=name;*p;p++)*p&=127;
    eq=strchr(name,'=');
    if(eq)*eq++=0;
    p=find_alias(name);
    if(remove){if(!p)return -1;*p=0;return 1;}
    if(!eq){if(!p)return -1;show_alias(p);return 1;}
    if(!*name||!*eq||strlen(name)+strlen(eq)>62)return -1;
    if(!p)for(i=0;i<5;i++)if(!*b->aliases[i]){p=b->aliases[i];break;}
    if(!p)return -1;
    strcpy(p,name);strcpy(p+strlen(name)+1,eq);
    return 1;
}
static void alias_expand(void){
    u8 i=0,k;
    char *s,*p,*word;
    while(i<b->count&&!bad){
        if(types[i]!=1||(i&&types[i-1]==1)){i++;continue;}
        s=find_alias(words[i]);
        if(!s){i++;continue;}
        s+=strlen(s)+1;k=i;
        while(*s){
            while(*s==' ')s++;
            if(!*s)break;
            p=s;while(*p&&*p!=' ')p++;
            word=insert_word(i,p-s,i==k);
            if(!word)return;
            memcpy(word,s,p-s);i++;s=p;
        }
        if(k==i)bad=1;
    }
}
