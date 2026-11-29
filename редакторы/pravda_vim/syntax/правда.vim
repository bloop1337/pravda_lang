if exists("b:current_synatx")
	finish
endif

syn keyword p_module подключить
syn keyword p_let    пусть 
syn keyword p_cond   если ежели иначе
syn keyword p_end    конец
syn keyword p_repeat пока 

hi def link p_module Statement
hi def link p_end    Keyword
hi def link p_let    Keyword 
hi def link p_cond   Conditional
hi def link p_repeat Repeat

let b:current_synatx = "pravda"
