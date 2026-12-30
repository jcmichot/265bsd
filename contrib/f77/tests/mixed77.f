      PROGRAM MIX
      IMPLICIT LOGICAL(L),DOUBLE PRECISION(D),REAL(R)
      DIMENSION L(2)
      DATA I /-3/,J /2/
      L(1)=.TRUE.
      L(2)=I.LT.J
      PRINT *,L(1).EQV.L(2)
      R=1.5
      PRINT *,R**2
      D=2D0
      PRINT *,D**3
      PRINT *,I
      END
