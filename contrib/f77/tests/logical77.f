      PROGRAM BOOL
      LOGICAL A,B,C
      INTEGER*2 I
      I=2
      A=.TRUE.
      B=.NOT.A
      C=(I.EQ.2).AND.A.OR.B
      PRINT *,C
      PRINT *,A.NEQV.C
      IF (C.AND..NOT.B) THEN
      PRINT *,I
      ENDIF
      STOP
      PRINT *,99
      END
