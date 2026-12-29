# Runs in the source directory of OpenBLAS 0.3.34 and corrects a mistake that is fixed in later versions:
# On Windows its AVX-512 kernel copies up to 512 rows into buffers for 341 rows. Large systems of equations
# then crash or, worse, get wrong solutions. https://github.com/OpenMathLib/OpenBLAS/issues/6232
set(file kernel/x86_64/dgemm_kernel_16x2_skylakex.S)
file(READ ${file} text)

function(correct old new)
  string(FIND "${text}" "${new}" done)
  if(NOT done EQUAL -1)
    return()  # corrected by an earlier run
  endif()
  string(FIND "${text}" "${old}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "${file} has changed. If this version of OpenBLAS contains the correction, remove this script.")
  endif()
  string(REPLACE "${old}" "${new}" text "${text}")
  set(text "${text}" PARENT_SCOPE)
endfunction()

correct("#define L_BUFFER_SIZE 512*8*4\n" "#define L_BUFFER_SIZE 512*8*6\n")
correct("#define LB2_OFFSET    512*8*2\n" "#define LB2_OFFSET    512*8*3\n")
# Windows only extends the stack page by page, so the two new pages have to be touched as well.
set(first_touch "#if   L_BUFFER_SIZE > 16384\n#define STACK_TOUCH \\\n")
correct("${first_touch}        movl    $0,  4096 * 4(%rsp)"
  "${first_touch}        movl    $0,  4096 * 6(%rsp);\\\n        movl    $0,  4096 * 5(%rsp);\\\n        movl    $0,  4096 * 4(%rsp)")
file(WRITE ${file} "${text}")
