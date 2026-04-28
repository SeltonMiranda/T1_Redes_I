# Cria dois "computadores virtuais" (namespaces)
ip netns add pc0
ip netns add pc1

# Cria o cabo virtual e conecta cada ponta a um PC
ip link add veth0 type veth peer name veth1
ip link set veth0 netns pc0
ip link set veth1 netns pc1

# Sobe as interfaces dentro dos namespaces
ip netns exec pc0 ip link set veth0 up
ip netns exec pc1 ip link set veth1 up