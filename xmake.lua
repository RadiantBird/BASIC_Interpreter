set_project("BASIC_Interpreter")
set_version("0.001")

set_languages("c++23")

set_rundir("$(curdir)")

target("basic")
    set_kind("binary")
    add_files("source/*.cpp")