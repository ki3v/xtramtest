; code: language=nasm tabSize=8
%include "defines.inc"
; ---------------------------------------------------------------------------
; VGA support, without running the card's own BIOS (which would need working RAM).
;
; The card is woken up, recognised, and put in 80x25 colour text at B8000, so the rest of the
; program sees it as a CGA card. If there is no VGA card, nothing changes.
;
; No RAM and no stack are used here. SP holds the type of the card.
; The 8x16 font is found by searching the card's ROM (C0000-CFFFF).
;
; Recognised: Western Digital / Paradise, Trident TVGA9000, Trident TVGA8900 family,
;             Cirrus Logic GD54xx. Any other VGA card gets the standard VGA registers only.
; ---------------------------------------------------------------------------
VGA_WD		equ	1
VGA_T9000	equ	2
VGA_T8900	equ	3
VGA_CIRRUS	equ	4
VGA_OTHER	equ	5
VGA_MARK	equ	5Ah		; In CRTC 0Eh, with the type in 0Fh: "we set this card up" (the cursor is off)

section_save
; ---------------------------------------------------------------------------
section .romdata
; ---------------------------------------------------------------------------
; Records: low byte of the index port (03xxh), first index, count, values. 0 = end.
tbl_vga_wd:	db 0CEh, 0Fh, 1, 05h				; unlock PR0 - PR4
		db 0CEh, 09h, 2, 0, 0				; PR0A, PR0B
		db 0CEh, 0Ch, 3, 0, 0, 0			; PR2, PR3, PR4
		db 0D4h, 29h, 8, 85h, 0, 05h, 0, 0, 0, 42h, 0	; PR10 - PR17
		db 0

tbl_vga_t9000:	db 0C4h, 0Bh, 1, 0				; select the 'old' registers
		db 0C4h, 0Dh, 2, 20h, 0A0h			; old mode control 2 and 1: VGA, 8 bit bus
		db 0
tbl_vga_t8900:	db 0C4h, 0Bh, 1, 0
		db 0C4h, 0Dh, 2, 20h, 0A0h
		db 0D4h, 28h, 2, 04h, 45h
		db 0
tbl_vga_t9000b:	db 0D4h, 1Eh, 1, 0
		db 0C4h, 0Dh, 1, 0				; new mode control 2: clock as it is
		db 0
tbl_vga_t8900b:	db 0D4h, 1Eh, 1, 0
		db 0D4h, 20h, 2, 18h, 0
		db 0D4h, 29h, 1, 44h
		db 0CEh, 0Fh, 2, 0, 0				; single bank mode
		db 0C4h, 0Dh, 1, 0
		db 0

tbl_vga_cirrus:	db 0C4h, 06h, 1, 12h				; unlock the extended registers
		db 0C4h, 07h, 2, 0, 0
		db 0C4h, 0Bh, 5, 4Ah, 5Bh, 42h, 7Eh, 08h	; video clocks; 16 bit video memory
		db 0C4h, 12h, 1, 0				; no hardware cursor
		db 0C4h, 16h, 1, 0D8h
		db 0C4h, 1Bh, 5, 2Bh, 2Fh, 1Fh, 33h, 1Ch	; video clocks; 50 MHz memory clock
		db 0D4h, 19h, 3, 0, 0, 0
		db 0CEh, 09h, 3, 0, 0, 0			; no bank offset
		db 0

tbl_vga_reset:	db 0C4h, 00h, 5, 01h, 00h, 03h, 00h, 03h	; sequencer, held in reset
		db 0
tbl_vga_text:	db 0C4h, 00h, 1, 03h				; sequencer runs
		db 0D4h, 11h, 1, 00h				; unlock CRTC registers 0 - 7
		db 0D4h, 00h, 25
		db 05Fh, 04Fh, 050h, 082h, 055h, 081h, 0BFh, 01Fh
		db 000h, 04Fh, 020h, 00Eh, 000h, 000h, 000h, 000h ; (20h: no cursor)
		db 09Ch, 08Eh, 08Fh, 028h, 01Fh, 096h, 0B9h, 0A3h, 0FFh
		db 0CEh, 00h, 9, 0, 0, 0, 0, 0, 10h, 0Eh, 0, 0FFh
		db 0
tbl_vga_font:	db 0C4h, 02h, 1, 04h				; write to plane 2, linear
		db 0C4h, 04h, 1, 06h
		db 0CEh, 05h, 2, 00h, 04h
		db 0
tbl_vga_text2:	db 0C4h, 02h, 1, 03h				; back to text
		db 0C4h, 04h, 1, 03h
		db 0CEh, 05h, 2, 10h, 0Eh
		db 0
tbl_vga_attr:	db 0Ch, 0, 0Fh, 8, 0				; attribute controller 10h - 14h

; Trident memory configurations to try (3C4h index 0Ch): AND and OR value for the power-up setting
tbl_tmem:	db 0FEh,80h, 1Ch,0A2h, 1Ch,0E2h, 1Ch,0A0h, 1Ch,0C2h, 1Ch,0C0h, 1Ch,82h, 1Ch,80h, 1Ch,0E0h
		db 1Ch,22h, 1Ch,20h, 1Ch,62h, 1Ch,42h, 1Ch,40h, 1Ch,00h
TMEM_N		equ	($ - tbl_tmem) / 2

vga_names:	dw vga_name_wd, vga_name_t9000, vga_name_t8900, vga_name_cirrus, vga_name_other
vga_name_wd:	asciiz "Western Digital / Paradise"
vga_name_t9000:	asciiz "Trident TVGA9000"
vga_name_t8900:	asciiz "Trident TVGA8900"
vga_name_cirrus: asciiz "Cirrus Logic GD54xx"
vga_name_other:	asciiz "standard (not recognised)"
vga_label:	asciiz "VGA: "

; ---------------------------------------------------------------------------
section .lib
; ---------------------------------------------------------------------------
; input: ds:si = table. Destroys ax, bx, cx, dx. SI ends after the table.
vga_table:
		mov	dh, 3
	.rec:	lodsb
		mov	dl, al
		or	al, al			; end of the table?
		jz	.done
		lodsw				; AL = first index, AH = count
		mov	bx, ax
		mov	cl, ah
		xor	ch, ch
	.val:	lodsb
		mov	ah, al			; AH = value
		mov	al, bl			; AL = index
		out	dx, ax
		inc	bx
		loop	.val
		jmp	.rec
	.done:	bpret

; Show the recognised card on the screen. (We have a stack now.)
vga_show:
		mov	ax, ss
		cmp	ax, SEG_CGA_VRAM
		jne	.done			; not running on a colour card
		mov	dx, IO_CGA_IDX
		mov	al, 0Eh
		out	dx, al
		inc	dx
		in	al, dx
		cmp	al, VGA_MARK
		jne	.done			; not set up by us
		dec	dx
		mov	al, 0Fh
		out	dx, al
		inc	dx
		in	al, dx
		dec	al
		cmp	al, VGA_OTHER
		jae	.done
		mov	bl, al
		xor	bh, bh
		shl	bx, 1
		push	ds
		push	cs
		pop	ds
		mov	ah, subtitle_attr
		call	scr_set_attr
		mov	dx, (2 << 8) | 1	; line 2, column 1
		call	scr_goto
		mov	si, vga_label
		call	scr_puts
		mov	si, [vga_names + bx]
		call	scr_puts
		pop	ds
	.done:	ret

; ---------------------------------------------------------------------------
section_restore
; ---------------------------------------------------------------------------

; Write a value to the hidden command register of the DAC
%macro dac_command 1
		mov	dx, 3C8h
		in	al, dx			; restart the sequence
		mov	dl, 0C6h
		in	al, dx
		in	al, dx
		in	al, dx
		in	al, dx
		mov	al, %1
		out	dx, al
		mov	al, 0FFh		; mask
		out	dx, al
%endmacro

init_vga:
		mov	ax, cs
		mov	ds, ax
		cld
		xor	cx, cx			; give the card some time after power on
		loop	$

		; Wake the card up, the same way the card's BIOS does; try twice.
		mov	bx, 2
	.wake:	mov	dx, 3C3h
		xor	ax, ax
		out	dx, al
		mov	dx, 46E8h
		mov	ax, 16h			; setup mode
		out	dx, ax
		mov	dx, 102h
		mov	ax, 1			; wake up
		out	dx, ax
		mov	dx, 46E8h
		mov	ax, 0Eh			; normal operation
		out	dx, ax
		xor	ax, ax
		mov	dx, 4AE8h
		out	dx, ax

		; Is there a VGA card? Its 'miscellaneous output' register can be read back.
		mov	dx, 3C2h
		mov	al, 63h
		out	dx, al
		mov	dl, 0CCh
		in	al, dx
		cmp	al, 63h
		je	.detect
		xor	cx, cx
		loop	$
		dec	bx
		jnz	.wake
		jmp	.no_vga

; ---------------------------------------------------------------------------
; Which one?
; ---------------------------------------------------------------------------
	.detect:
		; Cirrus Logic: 3C4h index 06h reads 12h when unlocked, 0Fh when locked.
		mov	dl, 0C4h
		mov	ax, 1206h
		out	dx, ax
		inc	dx
		in	al, dx
		cmp	al, 12h
		jne	.not_cirrus
		mov	al, 0
		out	dx, al
		in	al, dx
		cmp	al, 0Fh
		jne	.not_cirrus
		mov	sp, VGA_CIRRUS
		mov	si, tbl_vga_cirrus
		jmp	.found

	.not_cirrus:
		; Trident: 3C4h index 0Bh holds the chip version, x3h. Index 03h is cleared first, in case 0Bh is a mirror of it.
		mov	dl, 0C4h
		mov	ax, 0003h
		out	dx, ax
		mov	ax, 000Bh
		out	dx, ax
		inc	dx
		in	al, dx
		mov	ah, al
		and	al, 0Fh
		cmp	al, 3
		jne	.not_trident
		mov	sp, VGA_T9000
		mov	si, tbl_vga_t9000
		cmp	ah, 43h			; TVGA9000i
		je	.found
		cmp	ah, 23h			; TVGA9000(B)
		je	.found
		mov	sp, VGA_T8900
		mov	si, tbl_vga_t8900
		jmp	.found

	.not_trident:
		; Western Digital: 3CEh index 09h can only be changed when index 0Fh is 5.
		mov	dl, 0CEh
		mov	ax, 050Fh
		out	dx, ax
		mov	ax, 1509h
		out	dx, ax
		inc	dx
		in	al, dx
		cmp	al, 15h
		jne	.other
		dec	dx
		mov	ax, 000Fh
		out	dx, ax
		mov	ax, 2A09h		; must be ignored now
		out	dx, ax
		inc	dx
		in	al, dx
		cmp	al, 15h
		jne	.other
		mov	sp, VGA_WD
		mov	si, tbl_vga_wd
		jmp	.found

	.other:
		mov	sp, VGA_OTHER
		jmp	.reset

; ---------------------------------------------------------------------------
; Registers of the chip, then the standard VGA registers for 80x25 colour text
; ---------------------------------------------------------------------------
	.found:
		bpcall	vga_table
	.reset:
		mov	si, tbl_vga_reset
		bpcall	vga_table

		cmp	sp, VGA_WD
		jne	.pre_trident
		mov	dl, 0CEh		; PR1: keep the ROM strap bit. 256 KB.
		mov	al, 0Bh
		out	dx, al
		inc	dx
		in	al, dx
		and	al, 1
		or	al, 44h
		out	dx, al
		jmp	.clock

	.pre_trident:
		cmp	sp, VGA_T9000
		je	.trident
		cmp	sp, VGA_T8900
		jne	.clock
	.trident:
		mov	dl, 0C4h
		mov	al, 0Bh
		out	dx, al
		inc	dx
		in	al, dx			; select the 'new' registers
		dec	dx
		mov	ax, 820Eh		; new mode control 1: bank 0, index 0Ch unlocked
		out	dx, ax
		cmp	sp, VGA_T9000
		jne	.t_cfg
		mov	ax, 2407h		; TVGA9000i: connects the built-in DAC. Ignored unless unlocked (above).
		out	dx, ax
	.t_cfg:
		mov	al, 0Ch
		out	dx, al
		inc	dx
		in	al, dx
		mov	ss, ax			; keep the power-up setting (SS is not used yet)
		or	al, 0C0h
		and	al, 0DEh		; slow decode, assume (at least) four DRAM chips
		cmp	sp, VGA_T8900
		je	.t_mem
		or	al, 02h
	.t_mem:	out	dx, al
		cmp	sp, VGA_T9000
		je	.t9000
		mov	dx, 3C6h
		mov	al, 8Dh			; DAC control, as the card's BIOS does (CRTC 29h bit 0 is set here)
		out	dx, al
		jmp	.t_dac_ok

		; TVGA9000i: the same steps as BIOS D4.01E. Registers 28h and 29h hold power-up settings:
		; change only the bits that the BIOS changes.
	.t9000:	mov	dx, 3D4h
		mov	al, 28h
		out	dx, al
		inc	dx
		in	al, dx
		test	al, 0Ch
		jnz	.t_28
		or	al, 04h
		out	dx, al
	.t_28:
		dac_command 0
		mov	dx, 3D4h
		mov	al, 29h
		out	dx, al
		inc	dx
		in	al, dx
		mov	bl, al
		or	al, 1
		out	dx, al
		mov	dx, 3C6h
		mov	al, 8Dh
		out	dx, al
		mov	dx, 3D5h
		mov	al, bl
		and	al, 0FEh
		out	dx, al
		dac_command 4
		mov	al, 8Dh
		out	dx, al
		mov	al, 0
		inc	dx
		out	dx, al
		mov	al, 0FFh
		dec	dx
		out	dx, al

		mov	dx, 3CEh		; clock select (port 3DBh), enabled by index 0Fh bit 2
		mov	ax, 040Fh
		out	dx, ax
		mov	dx, 3C2h
		mov	al, 67h
		out	dx, al
		mov	dx, 3DBh
		mov	al, 1
		out	dx, al
		mov	dx, 3C2h
		mov	al, 67h
		out	dx, al
		mov	dx, 3CEh
		mov	ax, 000Fh
		out	dx, ax

		dac_command 10h
		mov	dx, 3C7h
		mov	ax, 0008h
		out	dx, ax
		dec	dx
		mov	al, 0
		out	dx, al
		dac_command 0
	.t_dac_ok:
		mov	si, tbl_vga_t9000b
		cmp	sp, VGA_T9000
		je	.t_tab
		mov	dl, 0DBh
		mov	al, 1			; clock select
		out	dx, al
		mov	si, tbl_vga_t8900b
	.t_tab:	bpcall	vga_table

	.clock:
		mov	dx, 3C2h
		mov	al, 67h			; 28.322 MHz, 400 lines, 70 Hz, CRTC at 3D4h
		out	dx, al
		mov	si, tbl_vga_text
		bpcall	vga_table

; ---------------------------------------------------------------------------
; Trident: two or (at least) four DRAM chips? Cirrus Logic: 8 or 16 bit video memory?
; With the wrong setting, data does not stick.
; ---------------------------------------------------------------------------
		xor	bp, bp
		cmp	sp, VGA_T9000
		jae	.mem_go
		jmp	.mem_ok
	.mem_go:
		cmp	sp, VGA_CIRRUS
		jb	.mem_trident
		je	.mem_cirrus
		jmp	.mem_ok

	.mem_cirrus:
		xor	cx, cx
		loop	$
		mov	ax, SEG_CGA_VRAM
		mov	es, ax
		xor	di, di
		mov	ax, 0A5C3h
		stosw
		mov	bx, ax
		xor	ax, ax
		stosw
		stosw
		cmp	bx, [es:di-6]
		je	.mem_c1
		mov	dx, 3C4h
		mov	ax, 000Fh		; 8 bit
		out	dx, ax
	.mem_c1: jmp	.mem_ok

	; Try every setting, first at the speed the board starts with, then with port 61h bit 2 set.
	.mem_trident:
		mov	ax, SEG_CGA_VRAM
		mov	es, ax
		mov	dx, 3C4h
		mov	al, 0Fh			; no 16 bit ROM access
		out	dx, al
		inc	dx
		in	al, dx
		and	al, 7Fh
		out	dx, al
	.m_try:
		cmp	bp, TMEM_N
		jne	.m_speed
		in	al, IO_PPI_B
		or	al, PPIB_TURBO
		out	IO_PPI_B, al
	.m_speed:
		mov	si, bp
		cmp	si, TMEM_N
		jb	.m_set
		sub	si, TMEM_N
	.m_set:	shl	si, 1
		mov	dx, 3C4h
		mov	al, 0Ch
		out	dx, al
		inc	dx
		mov	ax, ss
		and	al, [tbl_tmem + si]
		or	al, [tbl_tmem + si + 1]
		out	dx, al
		xor	cx, cx
		loop	$
		mov	bl, 0
	.m_pat:	xor	di, di
		mov	cx, 4096
	.m_w:	mov	ax, di
		xor	al, ah
		xor	al, bl
		stosb
		loop	.m_w
		xor	di, di
		mov	cx, 4096
	.m_r:	mov	ax, di
		xor	al, ah
		xor	al, bl
		scasb
		loope	.m_r
		jne	.m_bad
		not	bl
		or	bl, bl
		jnz	.m_pat
		jmp	.mem_ok			; this one works
	.m_bad:	inc	bp
		cmp	bp, TMEM_N * 2
		jb	.m_try
		mov	bp, 0FFFFh		; none works
	.mem_ok:

; ---------------------------------------------------------------------------
; Palette: the 16 CGA colours
; ---------------------------------------------------------------------------
		mov	dx, 3C8h
		in	al, dx
		mov	dl, 0C6h
		in	al, dx			; four reads open the hidden command register of some DACs
		in	al, dx
		in	al, dx
		in	al, dx
		xor	ax, ax			; normal palette mode
		out	dx, al
		mov	dl, 0C8h
		in	al, dx			; (close it again)
		mov	dl, 0C6h
		mov	al, 0FFh
		out	dx, al			; mask
		mov	dl, 0C8h
		xor	bx, bx			; BL = colour number (bits: intensity, R, G, B)
		mov	al, 0
		out	dx, al
		inc	dx
	.dac1:	mov	bh, bl
		mov	cx, 3
	.dac2:	mov	al, 0
		test	bh, 4
		jz	.dac3
		mov	al, 42
	.dac3:	test	bl, 8
		jz	.dac4
		add	al, 21
	.dac4:	out	dx, al
		shl	bh, 1
		loop	.dac2
		inc	bx
		cmp	bl, 16
		jb	.dac1

		cmp	bp, 0FFFFh		; no working memory setting: make the whole screen red
		jne	.not_red
		mov	dx, 3C8h
		mov	al, 0
		out	dx, al
		inc	dx
		mov	cx, 256
	.red:	mov	al, 42
		out	dx, al
		mov	al, 0
		out	dx, al
		out	dx, al
		loop	.red
	.not_red:

; ---------------------------------------------------------------------------
; Font: 256 characters of 16 bytes to plane 2 (32 bytes per character)
; ---------------------------------------------------------------------------
		mov	si, tbl_vga_font
		bpcall	vga_table
		mov	ax, 0A000h
		mov	es, ax
		mov	ax, SEG_VIDEO_BIOS
		mov	ds, ax
		xor	si, si			; find it: look for the lower half of the smiley face (character 1)
		xor	cx, cx
	.find:	inc	si
		cmp	word [si], 8199h
		loopne	.find
		jcxz	.copy			; not there at all: carry on, the beeps still work
		cmp	word [si+2], 7E81h
		jne	.find
	.copy:	sub	si, 24
		xor	di, di
	.char:	mov	cx, 8
		rep	movsw
		add	di, 16
		cmp	di, 8192
		jb	.char
		mov	ax, cs
		mov	ds, ax
		mov	si, tbl_vga_text2
		bpcall	vga_table

		cmp	sp, VGA_T9000		; lock index 0Ch again
		je	.t_lock
		cmp	sp, VGA_T8900
		jne	.mark
	.t_lock: mov	dx, 3C4h
		mov	ax, 020Eh
		out	dx, ax

	.mark:	mov	dx, IO_CGA_IDX
		mov	ax, (VGA_MARK << 8) | 0Eh
		out	dx, ax
		mov	ax, sp
		mov	ah, al
		mov	al, 0Fh
		out	dx, ax

; ---------------------------------------------------------------------------
; Attribute controller. Its last write (20h) turns the picture on.
; ---------------------------------------------------------------------------
		mov	dx, IO_CGA_STAT
		in	al, dx			; reset the index/data flip-flop
		mov	dl, 0C0h
		xor	ax, ax
		mov	cx, 16
	.ac1:	out	dx, al			; index ...
		out	dx, al			; ... and the same value
		inc	ax
		loop	.ac1
		mov	si, tbl_vga_attr
		mov	cl, 5
	.ac2:	out	dx, al			; index 10h to 14h
		mov	ah, al
		lodsb
		out	dx, al
		mov	al, ah
		inc	ax
		loop	.ac2
		mov	al, 20h
		out	dx, al

	.no_vga:
