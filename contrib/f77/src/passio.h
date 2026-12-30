/* Sequential file streams, shared by independent foreground passes.
 * Inputs and outputs are V7 regular files, never shell capture buffers.
 * Output must not exist; remove only the inode created by this pass on error.
 * Fixed-size input and output buffers, independent of source length. */
#ifdef F77_X80
#include "lib.h"
#include <string.h>
#elif defined(F77_BRK32)
#include "brkio.h"
#else
#include <stdio.h>
#include <string.h>
#include <errno.h>
#endif

/* Internal X80 calls append a final argument. Standalone pass invocations
 * keep their old argument counts and never launch a successor. */
#if defined(F77_X80) && !defined(F77_MOCK_X80)
#define NATIVE_PIPE 1
#define JOB "/tmp/f77job/"
static int next_pass(const char *command,const char *args)
{
    strcpy(os->arguments,args);
    os->command=(char *)command;
    os->monitor->m->refresh=7;
    return 0;
}
#endif
#define PASS_LIMIT 65535UL
#ifndef PASS_BUFFER
#ifdef F77_FAR
#define PASS_BUFFER 64
#else
#define PASS_BUFFER 512
#endif
#endif
typedef struct {
#ifdef F77_X80
    unsigned int ino;
#elif defined(F77_BRK32)
    unsigned char fd;
    unsigned long position;
#else
    FILE *file;
#endif
    unsigned long size, offset;
    unsigned int cursor, count;
    unsigned char data[PASS_BUFFER];
} PassInput;

typedef struct {
#ifdef F77_X80
    unsigned int ino;
#elif defined(F77_BRK32)
    unsigned char fd;
#else
    FILE *file;
#endif
    const char *path;
    unsigned int size;
    unsigned int count;
    unsigned char data[PASS_BUFFER];
} PassOutput;

static int in_open(PassInput *in, const char *path)
{
    in->offset=0;
    in->cursor=in->count=0;
#ifdef F77_X80
    in->ino=vol->find(path);
    if(!in->ino || (vol->mode(in->ino)&0170000)!=REGULAR)return 0;
    in->size=vol->size(in->ino);
#elif defined(F77_BRK32)
    in->fd=b32open(path,0);
    if(in->fd==255)return 0;
#ifdef F77_BRKSTREAM
    /* Lexer and parser only: sequential reads discover EOF naturally.
     * The grammar pass independently checks the exact table length. */
    in->size=PASS_LIMIT;in->position=0;
#else
    /* Seek past EOF is rejected by 0.27.8, so binary search the size.
     * The spool format has a 65535-byte limit. */
    if(b32seek(in->fd,65536UL)){b32close(in->fd);return 0;}
    {
        unsigned long low=0,high=65536UL,mid;
        while(high-low>1){
            mid=(low+high)/2;
            if(b32seek(in->fd,mid))low=mid;else high=mid;
        }
        in->size=low;
    }
    in->position=65536UL; /* initial position unknown after probes */
#endif
#else
    in->file=fopen(path,"rb");
    if(!in->file)return 0;
    if(fseek(in->file,0,SEEK_END)){fclose(in->file);return 0;}
    in->size=(unsigned long)ftell(in->file);
    if(fseek(in->file,0,SEEK_SET)){fclose(in->file);return 0;}
#endif
    return 1;
}

static int in_read_at(PassInput *in, unsigned long at, unsigned char *buf, unsigned int n)
{
    if(at>in->size || n>in->size-at)return 0;
#ifdef F77_X80
    return vol->read(in->ino,at,buf,n)==n;
#elif defined(F77_BRK32)
    if(at!=in->position&&!b32seek(in->fd,at))return 0;
    if(!b32read(in->fd,buf,n)){in->position=65536UL;return 0;}
    in->position=at+n;return 1;
#else
    return !fseek(in->file,(long)at,SEEK_SET) && fread(buf,1,n,in->file)==n;
#endif
}

static int in_byte(void *context)
{
    PassInput *in=context;
    unsigned int n;
    if(in->cursor==in->count){
#if defined(F77_BRK32) && defined(F77_BRKSTREAM)
        int got;
        if(in->offset==PASS_LIMIT){
            got=b32read_some(in->fd,in->data,1);
            return got==0?-1:-2;
        }
        n=PASS_BUFFER;
        if(PASS_LIMIT-in->offset<n)n=(unsigned int)(PASS_LIMIT-in->offset);
        got=b32read_some(in->fd,in->data,n);
        if(got<=0)return got==0?-1:-2;
        in->offset+=got;in->position+=got;in->cursor=0;in->count=got;
#else
        if(in->offset==in->size)return -1;
        n=PASS_BUFFER;
        if(in->size-in->offset<PASS_BUFFER)n=(unsigned int)(in->size-in->offset);
        if(!in_read_at(in,in->offset,in->data,n))return -2;
        in->offset+=n;
        in->cursor=0;
        in->count=n;
#endif
    }
    return (int)in->data[in->cursor++];
}

/* Rewinds within an already fetched V7 block require no I/O. */
static void in_seek(PassInput *in,unsigned long at)
{
#if (!defined(F77_FAR) && !defined(F77_SMALLIO)) || defined(F77_REUSE_BLOCK)
    unsigned long base=in->offset-in->count;
    if(at>=base&&at<=in->offset)in->cursor=(unsigned int)(at-base);
    else
#endif
    {in->offset=at;in->cursor=in->count=0;}
}
static void in_close(PassInput *in)
{
#ifdef F77_X80
    (void)in;
#elif defined(F77_BRK32)
    b32close(in->fd);
#else
    fclose(in->file);
#endif
}

static int out_open(PassOutput *out, const char *path)
{
    out->path=path;
    out->count=0;
    out->size=0;
#ifdef F77_X80
    out->ino=0;
    return !vol->find(path);
#elif defined(F77_BRK32)
    out->fd=b32open(path,2); /* exclusive creation */
    return out->fd!=255;
#else
    /* Exclusive creation, including an existing empty file. */
    out->file=fopen(path,"wbx");
    return out->file!=0;
#endif
}

static int out_flush(PassOutput *out)
{
    if(!out->count)return 1;
#ifdef F77_X80
    if(!out->ino){
        if(vol->find(out->path))return 0;
        out->ino=os->save((char*)out->path,out->data,out->count,0);
        if(!out->ino)return 0;
    }else if(vol->write(out->ino,out->size,out->data,out->count)!=out->count)return 0;
#elif defined(F77_BRK32)
    if(!b32write(out->fd,out->data,out->count))return 0;
#else
    if(fwrite(out->data,1,out->count,out->file)!=out->count)return 0;
#endif
    out->size+=out->count;
    out->count=0;
    return 1;
}

static int out_byte(PassOutput *out,unsigned char c)
{
    if(out->count >= (unsigned int)PASS_LIMIT-out->size)return 0;
    out->data[out->count++]=c;
    if(out->count==PASS_BUFFER)return out_flush(out);
    return 1;
}
static int out_bytes(PassOutput *out,const char *s,unsigned int n)
{
#if defined(F77_FAR) || defined(F77_SMALLIO)
    while(n--)if(!out_byte(out,(unsigned char)*s++))return 0;
#else
    unsigned int chunk;
    if(n>(unsigned int)PASS_LIMIT-out->size-out->count)return 0;
    while(n){
        chunk=PASS_BUFFER-out->count;
        if(chunk>n)chunk=n;
        memcpy(out->data+out->count,s,chunk);
        out->count+=chunk;s+=chunk;n-=chunk;
        if(out->count==PASS_BUFFER&&!out_flush(out))return 0;
    }
#endif
    return 1;
}

static int out_end(PassOutput *out,int success)
{
    if(success)success=out_flush(out);
#ifdef F77_X80
    if(!success && out->ino && vol->find(out->path)==out->ino)
        vol->unlink(out->path,0);
#elif defined(F77_BRK32)
    b32close(out->fd);
    if(!success)b32unlink(out->path);
#else
    if(fclose(out->file))success=0;
    if(!success)remove(out->path);
#endif
    return success;
}

static int pass_error(const char *msg)
{
#ifdef F77_X80
    puts80(msg);
#elif defined(F77_BRK32)
    b32message(msg);
#else
    fprintf(stderr,"%s\n",msg);
#endif
    return 2;
}

static void pass_ok(const char *msg)
{
#ifdef F77_X80
    puts80(msg);
#elif defined(F77_BRK32)
    b32message(msg);
#else
    puts(msg);
#endif
}
