if exists("b:current_syntax")
	finish
endif

syn keyword pravda_keyword фн пусть пока верни конец
syn keyword pravda_keyword то ежели если иначе и или

syn keyword pravda_types нат нат8 нат16 нат32 лог
syn keyword pravda_types цел цел8 цел16 цел32 строка

syn keyword pravda_const истина ложь

syn match   pravda_number  '\d\+'
syn match   pravda_comment '//.*$' 
syn region  pravda_string start='"' end='"' 

hi def link pravda_keyword Keyword
hi def link pravda_types   Type 
hi def link pravda_const   Constant 
hi def link pravda_number  Number 
hi def link pravda_comment Comment 
hi def link pravda_string  String 

let b:current_syntax = "pravda"
