
_start: 
    	mov r0,$100
	push r0

	call pow
	pop r0
	hlt

pow:
	mul r0,$2
	ret
