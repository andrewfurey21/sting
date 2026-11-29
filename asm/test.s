

# This should parse correctly.
        .file "idk_where_this_came_from.c"
        .option nopic;; .attribute arch, "some_arch_string"

	.attribute unaligned_access, 0; .attribute stack_align, 16

	.text # for some reason gcc outputted this.
        .text
        .text ; .text # just doing multiple to try break stuff.
        ; ;
	.section	$__section..._name_..forstrings,"aMS",@progbits,1
first_string: .align 3 .string	"string 1!!"

	.align	3
.align: .asciz "string 2!!"

	.align	3
$_third_string...:
	.ascii "\"string 3!!\"" ; .text

# list all instructions, pseudoinstructions, registers (+ aliases), %idents, @idents

# use every integer, string, char literal type, loc counter.

# list all directives
