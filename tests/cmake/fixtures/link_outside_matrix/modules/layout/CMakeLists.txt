ms_add_module(NAME layout)
# layout may depend on foundation and model, not on midi
target_link_libraries(ms_layout PUBLIC ms_midi)
