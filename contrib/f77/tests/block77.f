      PROGRAM BTEST
      INTEGER*2 I,J
      COMMON /X/ I,J
      PRINT *,I
      PRINT *,J
      END
      BLOCK DATA INIT
      INTEGER*2 A,B
      COMMON /X/ A,B
      DATA A /7/,B /-3/
      END
