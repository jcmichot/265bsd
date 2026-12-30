      PROGRAM COMP
      INTEGER I
      I=2
      GOTO (10,20,30),I
   10 PRINT *,10
      GOTO 40
   20 PRINT *,20
      GOTO 40
   30 PRINT *,30
   40 I=0
      GOTO (10,20,30),I
      PRINT *,99
      END
