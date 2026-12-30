      PROGRAM ZTEST
      CALL ADD
      CALL MUL
      END
      SUBROUTINE ADD
      COMPLEX A,B,C
      A=(2.0,3.0)
      B=(4.0,1.0)
      C=A+B
      PRINT *,REAL(C)
      PRINT *,AIMAG(C)
      END
      SUBROUTINE MUL
      COMPLEX A,B,C
      A=(2.0,3.0)
      B=(4.0,1.0)
      C=A*B
      PRINT *,REAL(C)
      PRINT *,AIMAG(C)
      END
