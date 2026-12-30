      PROGRAM MATHNM
      REAL A,B,SQRT
      INTEGER*2 I,SIN(2)
      I=2
      SIN(I)=7
      B=SIN(I)
      PRINT *,B
      A=3.0
      B=SQRT(A)
      PRINT *,B
      END
      REAL FUNCTION SQRT(X)
      REAL X
      SQRT=X+1.0
      END
