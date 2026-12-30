      PROGRAM FUN
      INTEGER*2 A,B,F,C
      A=5
      B=7
      C=F(A,B)
      PRINT *,C
      END
      INTEGER*2 FUNCTION F(X,Y)
      INTEGER*2 X,Y
      F=X+Y
      END
