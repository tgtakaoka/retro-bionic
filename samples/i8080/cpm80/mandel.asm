; ASCII art Mandelbrot set: ../arith/imandel.c in 8080 assembly for
; CP/M, with 16-bit integer arithmetic. For DRI's ASM and LOAD:
;	A>ASM B:MANDEL
;	A>LOAD B:MANDEL

BDOS	EQU	5		; CP/M entry point
CONOUT	EQU	2		; BDOS console output
FV	EQU	50		; fixed-point 1.0

	ORG	100H
START:	LXI	H,0
	DAD	SP
	SHLD	SAVESP
	LXI	SP,STACK	; the CCP's own stack is too shallow
	CALL	MANDEL
	LHLD	SAVESP
	SPHL
	RET			; back to the CCP

; Print one 79x25 frame of the Mandelbrot set: each point is its
; escape iteration in hex, or a space if it does not escape in 16.
MANDEL:	MVI	A,0F4H		; -12
	STA	VY		; Y=-12
LOOPY:	MVI	A,0CFH		; -49
	STA	VX		; X=-49
LOOPX:	LDA	VX
	CALL	SEXBC		; BC=X
	LXI	D,229
	CALL	MUL16		; X*229
	MOV	B,H
	MOV	C,L
	LXI	D,100
	CALL	DIV16		; X*229/100
	SHLD	VC		; C=X*229/100
	SHLD	VA		; A=C
	LDA	VY
	CALL	SEXBC		; BC=Y
	LXI	D,416
	CALL	MUL16		; Y*416
	MOV	B,H
	MOV	C,L
	LXI	D,100
	CALL	DIV16		; Y*416/100
	SHLD	VD		; D=Y*416/100
	SHLD	VB		; B=D
	XRA	A
	STA	VI		; I=0
LOOPI:	LHLD	VB
	MOV	B,H
	MOV	C,L
	LXI	D,FV
	CALL	DIV16		; B/F
	SHLD	VQ		; Q=B/F
	XCHG			; DE=Q, the shorter multiplier
	LXI	B,-FV
	CALL	MUL16		; -Q*F
	XCHG
	LHLD	VB
	DAD	D		; B-Q*F
	SHLD	VS		; S=B-Q*F
	LHLD	VB
	MOV	B,H
	MOV	C,L
	XCHG
	CALL	MUL16		; B*B
	PUSH	H		; push B*B
	LHLD	VA
	MOV	B,H
	MOV	C,L
	XCHG
	CALL	MUL16		; A*A
	POP	D		; pop B*B
	MOV	A,L
	SUB	E
	MOV	C,A
	MOV	A,H
	SBB	D
	MOV	B,A		; A*A-B*B
	LXI	D,FV
	CALL	DIV16		; (A*A-B*B)/F
	XCHG
	LHLD	VC
	DAD	D		; (A*A-B*B)/F+C
	PUSH	H		; push (A*A-B*B)/F+C
	LHLD	VA
	MOV	B,H
	MOV	C,L
	LHLD	VS
	XCHG
	CALL	MUL16		; A*S
	MOV	B,H
	MOV	C,L
	LXI	D,FV
	CALL	DIV16		; A*S/F
	PUSH	H		; push A*S/F
	LHLD	VA
	MOV	B,H
	MOV	C,L
	LHLD	VQ
	XCHG
	CALL	MUL16		; A*Q
	POP	D		; pop A*S/F
	DAD	D		; A*Q+A*S/F
	DAD	H		; 2*(A*Q+A*S/F)
	XCHG
	LHLD	VD
	DAD	D		; 2*(A*Q+A*S/F)+D
	SHLD	VB		; B=2*(A*Q+A*S/F)+D
	POP	H		; pop (A*A-B*B)/F+C
	SHLD	VA		; A=(A*A-B*B)/F+C
	MOV	B,H
	MOV	C,L
	LXI	D,FV
	CALL	DIV16		; A/F
	SHLD	VP		; P=A/F
	MOV	B,H
	MOV	C,L
	XCHG
	CALL	MUL16		; P*P
	PUSH	H		; push P*P
	LHLD	VB
	MOV	B,H
	MOV	C,L
	LXI	D,FV
	CALL	DIV16		; B/F
	SHLD	VQ		; Q=B/F
	MOV	B,H
	MOV	C,L
	XCHG
	CALL	MUL16		; Q*Q
	POP	D		; pop P*P
	DAD	D		; P*P+Q*Q
	SHLD	VT		; T=P*P+Q*Q
	LDA	VT+1
	ORA	A
	JNZ	PRINTI		; if T>=256
	LDA	VT
	CPI	4+1
	JNC	PRINTI		; if 4<T
	LDA	VI
	INR	A
	STA	VI		; I+=1
	CPI	16
	JC	LOOPI		; if I<16
	MVI	A,' '
	JMP	PRINTC
PRINTI:	LDA	VI
	ADI	90H
	DAA
	ACI	40H
	DAA			; A='0'-'9','A'-'F'
PRINTC:	CALL	PUTCH
	LXI	H,VX
	INR	M		; X+=1
	MOV	A,M
	ORA	A
	JM	LOOPX		; if X<0
	CPI	30
	JC	LOOPX		; if X<30
	MVI	A,13
	CALL	PUTCH
	MVI	A,10
	CALL	PUTCH
	LXI	H,VY
	INR	M		; Y+=1
	MOV	A,M
	ORA	A
	JM	LOOPY		; if Y<0
	CPI	13
	JC	LOOPY		; if Y<13
	RET

; Print a character on the console
; @param A character
PUTCH:	PUSH	B
	PUSH	D
	PUSH	H
	MOV	E,A
	MVI	C,CONOUT
	CALL	BDOS		; the BDOS keeps no registers
	POP	H
	POP	D
	POP	B
	RET

; Sign extend A into BC
; @param A 8-bit value
; @return BC 16-bit value
SEXBC:	MOV	C,A
	RAL			; carry=sign(A)
	SBB	A		; A=-carry: 00H or 0FFH
	MOV	B,A
	RET

; Signed multiplication; result = multiplicand * multiplier
; @param BC multiplicand
; @param DE multiplier
; @return HL result
; @clobber A BC DE
; A 16-bit product is the same signed or unsigned; a negative
; multiplier is negated only to shorten the loop.
MUL16:	MOV	A,D
	ORA	A
	JP	UMUL16		; if multiplier >= 0
	CMA
	MOV	D,A
	MOV	A,E
	CMA
	MOV	E,A
	INX	D		; multiplier = -multiplier
	MOV	A,B
	CMA
	MOV	B,A
	MOV	A,C
	CMA
	MOV	C,A
	INX	B		; multiplicand = -multiplicand
				; fall through to UMUL16

; Unsigned multiplication; result = multiplicand * multiplier
; @param BC multiplicand
; @param DE multiplier
; @return HL result
; @clobber A BC DE
UMUL16:	LXI	H,0		; result=0
	JMP	UMULCK
UMULLP:	ORA	A		; clear carry
	MOV	A,D
	RAR
	MOV	D,A
	MOV	A,E
	RAR
	MOV	E,A		; multiplier >>= 1
	JNC	UMULNX		; if lsb(multiplier) == 0
	DAD	B		; result += multiplicand
UMULNX:	ORA	A		; clear carry
	MOV	A,C
	RAL
	MOV	C,A
	MOV	A,B
	RAL
	MOV	B,A		; multiplicand <<= 1
UMULCK:	MOV	A,D
	ORA	E
	JNZ	UMULLP		; while multiplier != 0
	RET

; Unsigned division; dividend / divisor = quotient ... remainder
; @param BC dividend
; @param DE divisor
; @return BC remainder
; @return HL quotient
; @clobber A DE
UDIV16:	MOV	A,D
	ORA	E
	RZ			; divide by zero
	MVI	L,1		; L=bits
	JMP	UDIVPR
UDIVPL:	ORA	A		; clear carry
	MOV	A,E
	RAL
	MOV	E,A
	MOV	A,D
	RAL
	MOV	D,A		; divisor <<= 1
	INR	L		; ++bits
UDIVPR:	MOV	A,C
	SUB	E
	MOV	A,B
	SBB	D
	JC	UDIVPE		; until divisor > dividend
	MOV	A,D
	ORA	A
	JP	UDIVPL		; while msb(divisor) == 0
UDIVPE:	MOV	A,L
	PUSH	PSW		; push bits
	MOV	H,B
	MOV	L,C		; HL=dividend
	XRA	A
	MOV	B,A
	MOV	C,A		; BC=quotient
	JMP	UDIVEN
UDIVLP:	PUSH	PSW		; push bits
	ORA	A		; clear carry
	MOV	A,D
	RAR
	MOV	D,A
	MOV	A,E
	RAR
	MOV	E,A		; divisor >>= 1
	ORA	A		; clear carry
	MOV	A,C
	RAL
	MOV	C,A
	MOV	A,B
	RAL
	MOV	B,A		; quotient <<= 1
UDIVEN:	MOV	A,L
	SUB	E
	MOV	L,A
	MOV	A,H
	SBB	D
	MOV	H,A		; dividend -= divisor
	JC	UDIVRA		; if dividend < 0
	INX	B		; quotient |= 1
	JMP	UDIVNX
UDIVRA:	DAD	D		; dividend += divisor
UDIVNX:	POP	PSW
	DCR	A		; --bits
	JNZ	UDIVLP		; while bits != 0
	PUSH	H		; remainder
	PUSH	B		; quotient
	POP	H
	POP	B
	RET

; Signed division; dividend / divisor = quotient ... remainder
; @param BC dividend
; @param DE divisor
; @return BC remainder of |dividend|/|divisor|
; @return HL quotient
; @clobber A DE
DIV16:	MOV	A,B
	XRA	D
	PUSH	PSW		; save high(dividend^divisor)
	MOV	A,B
	ORA	A
	JP	DIVABS
	CMA
	MOV	B,A
	MOV	A,C
	CMA
	MOV	C,A
	INX	B		; dividend = -dividend
DIVABS:	MOV	A,D
	ORA	A
	JP	DIVDO
	CMA
	MOV	D,A
	MOV	A,E
	CMA
	MOV	E,A
	INX	D		; divisor = -divisor
DIVDO:	CALL	UDIV16		; HL=quotient, BC=remainder
	POP	PSW		; A=high(dividend^divisor)
	ORA	A
	RP
	MOV	A,H
	CMA
	MOV	H,A
	MOV	A,L
	CMA
	MOV	L,A
	INX	H		; quotient=-quotient
	RET

; workspace
VC:	DS	2
VD:	DS	2
VA:	DS	2
VB:	DS	2
VP:	DS	2
VQ:	DS	2
VS:	DS	2
VT:	DS	2
VY:	DS	1
VX:	DS	1
VI:	DS	1
SAVESP:	DS	2
	DS	64
STACK:

	END	START
