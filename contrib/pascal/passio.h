/* Sequential file streams, shared by independent foreground passes.
 * Inputs and outputs are V7 regular files, never shell capture buffers.
 * Output must not exist; remove only the inode created by this pass on error.
 * 512-byte input and output buffers, independent of source length. */
#ifdef PASCAL_X80
#include "lib.h"
#include <string.h>
#else
#include <stdio.h>
#include <string.h>
#include <errno.h>
#endif

#define PASS_LIMIT 65535UL
typedef struct {
#ifdef PASCAL_X80
    unsigned int ino;
#else
    FILE *file;
#endif
    unsigned long size, offset;
    unsigned int cursor, count;
    unsigned char data[512];
} PassInput;

typedef struct {
#ifdef PASCAL_X80
    unsigned int ino;
#else
    FILE *file;
#endif
    const char *path;
    unsigned long size;
    unsigned int count;
    unsigned char data[512];
} PassOutput;

#ifdef PASCAL_X80
/* Consecutive foreground passes can borrow the first RAMWorks compiler
 * frame. On 128 KiB use the last AUX0 make queue page. Pascal recipes
 * reserve it by using at most 18 commands. Copy into the consumer's own
 * buffer before its allocator can reuse that frame. */
static void handoff(unsigned char op, unsigned char *data)
{
    if (*os->banks > 1)
        os->aux(op, os->monitor->bankmap[1], 0x40, data);
    else
        os->aux(op, 0, 0x1e, data);
}
#endif
static int in_open(PassInput *in, const char *path)
{
    in->offset=0;
    in->cursor=in->count=0;
#ifdef PASCAL_X80
    if (path[0]=='@' && path[1]=='#') {
        in->ino = 0;
        in->size = atoi(path+2);
        if (!in->size || in->size > 512)
            return 0;
        handoff(1, in->data);
        return 1;
    }
    in->ino=vol->find(path);
    if(!in->ino || (vol->mode(in->ino)&0170000)!=REGULAR)return 0;
    in->size=vol->size(in->ino);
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
#ifdef PASCAL_X80
    if (!in->ino) {
        if (buf != in->data + (unsigned)at)
            memmove(buf, in->data + (unsigned)at, n);
        return 1;
    }
    return vol->read(in->ino,at,buf,n)==n;
#else
    return !fseek(in->file,(long)at,SEEK_SET) && fread(buf,1,n,in->file)==n;
#endif
}

static int in_byte(void *context)
{
    PassInput *in=context;
    unsigned int n;
    if(in->cursor==in->count){
        if(in->offset==in->size)return -1;
        n=512;
        if(in->size-in->offset<512)n=(unsigned int)(in->size-in->offset);
        if(!in_read_at(in,in->offset,in->data,n))return -2;
        in->offset+=n;
        in->cursor=0;
        in->count=n;
    }
    return (int)in->data[in->cursor++];
}

static void in_close(PassInput *in)
{
#ifdef PASCAL_X80
    (void)in;
#else
    fclose(in->file);
#endif
}

static int out_open(PassOutput *out, const char *path)
{
    out->path=path;
    out->count=0;
    out->size=0;
#ifdef PASCAL_X80
    out->ino=0;
    return !vol->find(path);
#else
    /* Exclusive creation, including an existing empty file. */
    out->file=fopen(path,"wbx");
    return out->file!=0;
#endif
}

static int out_flush(PassOutput *out)
{
    if(!out->count)return 1;
#ifdef PASCAL_X80
    if(!out->ino){
        if(vol->find(out->path))return 0;
        out->ino=os->save((char*)out->path,out->data,out->count,0);
        if(!out->ino)return 0;
    }else if(vol->write(out->ino,out->size,out->data,out->count)!=out->count)return 0;
#else
    if(fwrite(out->data,1,out->count,out->file)!=out->count)return 0;
#endif
    out->size+=out->count;
    out->count=0;
    return 1;
}

static int out_byte(PassOutput *out,unsigned char c)
{
    if(out->size+out->count>=PASS_LIMIT)return 0;
    out->data[out->count++]=c;
    if(out->count==512)return out_flush(out);
    return 1;
}
static int out_bytes(PassOutput *out,const char *s,unsigned int n)
{
    unsigned int part;
    if (out->size + out->count + n > PASS_LIMIT)
        return 0;
    while (n) {
        part = 512 - out->count;
        if (part > n)
            part = n;
        memcpy(out->data + out->count, s, part);
        out->count += part;
        if (out->count == 512 && !out_flush(out))
            return 0;
        s += part;
        n -= part;
    }
    return 1;
}

static int out_end(PassOutput *out,int success)
{
    if(success)success=out_flush(out);
#ifdef PASCAL_X80
    if(!success && out->ino && vol->find(out->path)==out->ino)
        vol->unlink(out->path,0);
#else
    if(fclose(out->file))success=0;
    if(!success)remove(out->path);
#endif
    return success;
}

static int pass_error(const char *msg)
{
#ifdef PASCAL_X80
    puts80(msg);
#else
    fprintf(stderr,"%s\n",msg);
#endif
    return 2;
}

static void pass_ok(const char *msg)
{
#ifdef PASCAL_X80
    puts80(msg);
#else
    puts(msg);
#endif
}
