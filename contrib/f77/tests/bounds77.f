      PROGRAM BND
      INTEGER*2 A,B,I,J
      DIMENSION A(-2:2,0:1),B(0:1)
      I=-2
      J=0
      A(I,J)=7
      B(0)=2
      A(B(0),1)=13
      PRINT *,A(-2,0)
      PRINT *,A(2,1)
      END
