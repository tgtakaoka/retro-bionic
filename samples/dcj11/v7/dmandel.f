C     ASCII art Mandelbrot set: dmandel.c in Fortran 77, in double
C     precision.
      PROGRAM MANDEL
      INTEGER X, Y, I
      DOUBLE PRECISION CA, CB, A, B, T
      CHARACTER*79 LINE
      CHARACTER*16 DIGITS
      DATA DIGITS /'0123456789ABCDEF'/
      DO 30 Y = -12, 12
         DO 20 X = -49, 29
            CA = X * 0.0458D0
            CB = Y * 0.08333D0
            A = CA
            B = CB
            DO 10 I = 0, 15
               T = A * A - B * B + CA
               B = 2 * A * B + CB
               A = T
               IF (A * A + B * B .GT. 4) GO TO 15
   10       CONTINUE
            I = 16
   15       IF (I .LT. 16) THEN
               LINE(X+50:X+50) = DIGITS(I+1:I+1)
            ELSE
               LINE(X+50:X+50) = ' '
            END IF
   20    CONTINUE
         WRITE (6, 100) LINE
   30 CONTINUE
  100 FORMAT (A)
      END
