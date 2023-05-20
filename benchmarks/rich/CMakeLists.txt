get_filename_component(det_name ${CMAKE_CURRENT_LIST_DIR} NAME)
project(${CMAKE_PROJECT_NAME}_${det_name})

# sources
set(algo_exe_source ${CMAKE_CURRENT_SOURCE_DIR}/src/benchmark.cc)
file(GLOB algo_headers CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/include/*.h)
file(GLOB algo_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc)
list(REMOVE_ITEM algo_sources ${algo_exe_source})

# library
set(algo_lib ${PROJECT_NAME})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
add_library(${algo_lib} SHARED ${algo_sources})
target_compile_options(${algo_lib} PRIVATE -Wall -Wno-misleading-indentation)

# executable
set(algo_exe benchmark_${det_name}_reconstruction)
add_executable(${algo_exe} ${algo_exe_source})

# linking
target_link_libraries(${algo_exe}
  ${algo_lib}
  ROOT::Core
  ROOT::Hist
  podio::podio
  podio::podioRootIO
  EDM4EIC::edm4eic
  EDM4HEP::edm4hep
  spdlog::spdlog
  )

# installation
install(FILES
  ${algo_headers}
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
)
install(TARGETS ${algo_exe} ${algo_lib}
  EXPORT ${PROJECT_NAME}Targets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${CMAKE_PROJECT_NAME}
)
