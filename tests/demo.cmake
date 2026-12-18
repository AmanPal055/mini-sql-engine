execute_process(COMMAND "${CLI}"
    INPUT_FILE "${INPUT}"
    OUTPUT_VARIABLE actual ERROR_VARIABLE errors RESULT_VARIABLE status TIMEOUT 10)
file(READ "${EXPECTED}" expected)
string(REPLACE "\r\n" "\n" actual "${actual}")
if(NOT status STREQUAL "0" OR NOT actual STREQUAL expected OR errors)
    message(FATAL_ERROR "Exit ${status}\n${errors}\nExpected\n${expected}\nReceived\n${actual}")
endif()
