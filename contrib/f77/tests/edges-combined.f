      PROGRAM EDGE
      INTEGER*2 I,S
      INTEGER L
      S=-5
      DO 10 I=3,1,-1
      S=S+I
   10 CONTINUE
      DO 20 I=1,0
      S=99
   20 CONTINUE
      IF(S.NE.1) GOTO 30
      L=70000
      CALL ADD(S,L)
      PRINT *,S
      PRINT *,L
      GOTO 40
   30 PRINT *,999
   40 CONTINUE
      END
      SUBROUTINE ADD(A,B)
      INTEGER*2 A
      INTEGER B
      A=-A
      B=B+1
      END
