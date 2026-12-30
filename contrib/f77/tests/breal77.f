      PROGRAM BREAL
      REAL A
      DOUBLE PRECISION D
      COMMON /X/ A,D
      PRINT *,A
      PRINT *,D
      END
      BLOCK DATA
      REAL X
      DOUBLE PRECISION Y
      COMMON /X/ X,Y
      DATA X /-1.25/,Y /2.5D0/
      END
