      PROGRAM SPEC
      IMPLICIT INTEGER(A-H,O-Z)
      INTEGER*2 A
      INTEGER N
      PARAMETER (N=2)
      DIMENSION A(N,1,1,1,1,1,2)
      DATA I /7/
      A(2,1,1,1,1,1,2)=I+N
      J=A(2,1,1,1,1,1,2)
      PRINT *,J
      B=J+1
      PRINT *,B
      END
