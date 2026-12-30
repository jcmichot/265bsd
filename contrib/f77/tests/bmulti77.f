      PROGRAM BTEST
      INTEGER*2 I,J
      COMMON /X/ I
      COMMON /Y/ J
      PRINT *,I
      PRINT *,J
      END
      BLOCK DATA
      INTEGER*2 A
      COMMON /X/ A
      DATA A /13/
      END
      BLOCK DATA BINIT
      INTEGER*2 B
      COMMON /Y/ B
      DATA B /-8/
      END
