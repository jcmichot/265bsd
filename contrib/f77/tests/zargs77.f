      PROGRAM ZARG
      COMPLEX A
      A=(2.0,3.0)
      CALL NEG(A)
      PRINT *,REAL(A)
      PRINT *,AIMAG(A)
      END
      SUBROUTINE NEG(Z)
      COMPLEX Z
      Z=CONJG(Z)
      END
