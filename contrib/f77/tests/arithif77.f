      PROGRAM ARITH
      INTEGER I
      I=-1
      IF (I) 10,20,30
   10 PRINT *,I
      I=0
      IF (I) 40,20,40
   20 PRINT *,I
      I=1
      IF (I) 40,40,30
   30 PRINT *,I
      GOTO 50
   40 PRINT *,99
   50 CONTINUE
      END
