      PROGRAM RFUN
      REAL A,B,F,C
      A=1.5
      B=2.0
      C=F(A,B)
      PRINT *,C
      END
      REAL FUNCTION F(X,Y)
      REAL X,Y
      F=X*Y
      END
