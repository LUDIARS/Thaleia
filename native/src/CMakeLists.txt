# 依存の向き: 下のものほど、上のものを使う
thaleia_add_unit(support
  SOURCES collation.cpp environment.cpp json_shape.cpp number.cpp
  LINK portus::portus portus::web Lapilli::core)
thaleia_add_unit(text SOURCES normalize.cpp LINK thaleia_support)
thaleia_add_unit(runtime SOURCES config.cpp LINK thaleia_support)
thaleia_add_unit(store SOURCES json_file.cpp LINK thaleia_support)
thaleia_add_unit(initiative SOURCES store.cpp types.cpp LINK thaleia_runtime thaleia_store)
thaleia_add_unit(llm SOURCES claude.cpp LINK thaleia_support Lapilli::one_shot)
thaleia_add_unit(clients
  SOURCES anatomia.cpp augur.cpp discutere.cpp genius.cpp http_access.cpp ludus.cpp praeforma.cpp
  LINK thaleia_support)
