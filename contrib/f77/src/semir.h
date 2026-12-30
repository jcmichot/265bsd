#ifndef F77_SEMIR_H
#define F77_SEMIR_H
/* F7S5, one-byte opcode followed by a 32-bit LE argument.
 * IR_DECL packs symbol ID, type, formal/result flags and extent or a scalar storage key. */
#define IR_BEGIN 1
#define IR_DECL 2
#define IR_CONST 3
#define IR_LOAD 4
#define IR_ADD 5
#define IR_SUB 6
#define IR_MUL 7
#define IR_DIV 8
#define IR_NEG 9
#define IR_STORE 10
#define IR_PRINT 11
#define IR_END 12
#define IR_BODY 13
#define IR_ALOAD 14
#define IR_ASTORE 15
#define IR_EQ 16
#define IR_NE 17
#define IR_LT 18
#define IR_LE 19
#define IR_GT 20
#define IR_GE 21
#define IR_LABEL 22
#define IR_GOTO 23
#define IR_IF 24
#define IR_ELSE 25
#define IR_ENDIF 26
#define IR_DO 27
#define IR_ENDDO 28
#define IR_ROUTINE 29
#define IR_CALL 30
#define IR_ARG 31
#define IR_CALLEND 32
#define IR_RETURN 33
#define IR_EOF 34
#define IR_FCALL 35
#define IR_FCALLEND 36
#define IR_FP_CONST 37
#define IR_PRINT_LIST 38
#define IR_PRINT_END 39
#define IR_INTRINSIC 40
#define IR_BOOL 41
#define IR_NOT 42
#define IR_AND 43
#define IR_OR 44
#define IR_EQV 45
#define IR_NEQV 46
#define IR_POWER 47
#define IR_STOP 48
#define IR_ELSEIF 49
#define IR_STATIC 0x80000000UL
#define IR_STATIC_KEY(v) ((unsigned int)(((v)>>16)&32767UL))
#define IR_SYMBOLS 1024
#define IR_ID_MASK 1023UL
#define IR_TYPE_SHIFT 10
#define IR_FORMAL_SHIFT 14
#define IR_RESULT_SHIFT 15
#define IR_EXPR_DEPTH 16

static int ir_write(PassOutput *out,unsigned char opcode,unsigned long value)
{
    unsigned char i;
    if(!out_byte(out,opcode))return 0;
    for(i=0;i<4;i++){
        if(!out_byte(out,(unsigned char)value))return 0;
        value>>=8;
    }
    return 1;
}
#endif
