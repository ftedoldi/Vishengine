# Writes the culling shader of the engine with the test of the planes made to always pass, so that a test can compare what is drawn with
# and without culling. INPUT: the shader of the engine. OUTPUT: where the copy goes.
file(READ "${INPUT}" source)
set(planeTest "+ Planes[i].w < 0.0")
string(FIND "${source}" "${planeTest}" position)
if(position EQUAL -1)
    message(FATAL_ERROR "${INPUT} has no '${planeTest}' to replace: update Tests/MakeCullEverything.cmake")
endif()
string(REPLACE "${planeTest}" "+ Planes[i].w < -1e30" source "${source}")
file(WRITE "${OUTPUT}" "${source}")
