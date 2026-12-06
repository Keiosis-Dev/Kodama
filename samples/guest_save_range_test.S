// Original synthetic program: increment a persistent 64-bit counter at byte offset 8.
// Uses the private kd:save service, not a retail Switch filesystem ABI.
.text
.global guest_main
.macro request cmd, words, handle
 mov x0,#4
 str w0,[x19]
 mov x0,#\words
 str w0,[x19,#4]
 movz w0,#0x4653
 movk w0,#0x4943,lsl #16
 str w0,[x19,#16]
 str wzr,[x19,#20]
 mov w0,#\cmd
 str w0,[x19,#24]
 str wzr,[x19,#28]
 mov x0,x19
 mov x1,#4096
 mov x2,\handle
 svc #0x22
 cbnz x0,fail
.endm
guest_main:
 mov x19,#0x2000
 mov x20,#0x3000
 movz w0,#0x6d73
 movk w0,#0x003a,lsl #16
 str w0,[x20]
 mov x1,x20
 svc #0x1f
 cbnz x0,fail
 mov x21,x1
 // Initialize service manager with PID descriptor.
 mov w0,#4
 str w0,[x19]
 movz w0,#10
 movk w0,#0x8000,lsl #16
 str w0,[x19,#4]
 mov w0,#1
 str w0,[x19,#8]
 movz w0,#0x4653
 movk w0,#0x4943,lsl #16
 str w0,[x19,#32]
 mov x0,x19
 mov x1,#4096
 mov x2,x21
 svc #0x22
 cbnz x0,fail
 movz x0,#0x646b
 movk x0,#0x733a,lsl #16
 movk x0,#0x7661,lsl #32
 movk x0,#0x0065,lsl #48
 // little endian "kd:save" = 0x657661733a646b (7 bytes)
 str x0,[x19,#32]
 request 1,10,x21
 ldr w21,[x19,#12]
 request 0,8,x21
 request 1,8,x21
 ldr x22,[x19,#32]
 cbz x22,first
 cmp x22,#16
 b.ne fail
 str x20,[x19,#32]
 mov x0,#8
 str x0,[x19,#40]
 mov x0,#8
 str x0,[x19,#48]
 request 6,12,x21
 ldr x22,[x20]
 b increment
first:
 mov x22,#0
increment:
 add x22,x22,#1
 str x22,[x20]
 str x20,[x19,#32]
 mov x0,#8
 str x0,[x19,#40]
 mov x0,#8
 str x0,[x19,#48]
 request 7,12,x21
 request 4,8,x21
 mov x0,x22
 svc #7
fail:
 mov x0,#255
 .word 0xffffffff
