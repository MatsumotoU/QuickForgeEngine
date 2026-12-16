# Network のソースはこのフォルダーからの相対パスで明示する
add_library(Network STATIC
    "NetworkTransport.h"
    "windows/WindowsNetworkCore.cpp"
    "windows/WindowsNetworkCore.h"
    "windows/WindowsSinglePeerTransceiver.cpp"
    "windows/WindowsSinglePeerTransceiver.h"
)
qfe_set_source_group(Network)
qfe_add_standard_library_pch(Network)
target_link_libraries(Network PUBLIC EngineCore)
