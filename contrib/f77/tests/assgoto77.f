      PROGRAM ASS
      INTEGER I
      ASSIGN 10 TO I
      GOTO I,(10,20)
   10 PRINT *,10
      ASSIGN 20 TO I
      GOTO I
   20 PRINT *,20
      END
