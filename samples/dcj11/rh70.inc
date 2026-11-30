;;; -*- mode: asm; mode: flyspell-prog; -*-
;;; RH70 Massbus Controller with RP06 drives
RH70_CS1        =       RH70+0  ; Control and status 1
RH70_WC         =       RH70+2  ; Word count, negative
RH70_BA         =       RH70+4  ; Bus address
RH70_DA         =       RH70+6  ; Desired track and sector
RH70_CS2        =       RH70+10 ; Control and status 2: drive
RH70_DS         =       RH70+12 ; Drive status
RH70_ER1        =       RH70+14 ; Error 1
RH70_AS         =       RH70+16 ; Attention summary
RH70_DC         =       RH70+34 ; Desired cylinder
RH70_BAE        =       RH70+50 ; Bus address, bits 21-16
;;; Control and status 1
CS1_SC_bm       =       100000  ; Special condition
CS1_TRE_bm      =       40000   ; Transfer error
CS1_RDY_bm      =       200     ; Ready
CS1_IE_bm       =       100     ; Interrupt enable
CS1_SEARCH      =       30      ; Search function: ends with an attention
CS1_PRESET      =       20      ; Read-in preset function: volume valid, sector 0
CS1_WRITE       =       60      ; Write function
CS1_READ        =       70      ; Read function
CS1_GO_bm       =       1       ; Go
;;; Drive status
DS_ATA_bm       =       100000  ; Attention
DS_ERR_bm       =       40000   ; Error
DS_MOL_bm       =       10000   ; Medium online
DS_DRY_bm       =       200     ; Drive ready
DS_VV_bm        =       100     ; Volume valid
