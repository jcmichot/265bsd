      PROGRAM FIL
      INTEGER*2 I,J
      OPEN(UNIT=10,FILE='fio77.out')
      I=12
      J=-7
      WRITE(10,*) I,J
      REWIND 10
      READ(10,*) I,J
      PRINT *,I
      PRINT *,J
      CLOSE(10)
      END
