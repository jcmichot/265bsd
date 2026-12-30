      PROGRAM EDGE
      INTEGER*2 I,S
      S=-5
      DO 10 I=3,1,-1
      S=S+I
   10 CONTINUE
      IF(S.NE.1) GOTO 20
      CALL NEG(S)
   20 PRINT *,S
      END
      SUBROUTINE NEG(A)
      INTEGER*2 A
      A=-A
      END
