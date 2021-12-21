BUILD_DIR=build

CMAKE_DEBUG_FLAGS=-DENABLE_DEBUG=ON -DENABLE_TESTS=OFF -DENABLE_CPPCHECK=OFF -DENABLE_SANITIZERS=ON
CMAKE_TEST_FLAGS=${CMAKE_DEBUG_FLAGS} -DENABLE_COVERAGE=ON
MAKE_FLAGS=-j$(shell nproc)

CMAKE_CHECK_FLAGS=-DENABLE_DEBUG=ON -DENABLE_TESTS=OFF -DENABLE_CPPCHECK=ON -DENABLE_SANITIZERS=ON

PROTO_SRC_DIR:=common/rpc/proto
USER_PROTO_SRC_DIR:=user/model/proto
WORKER_PROTO_SRC_DIR:=worker/model/proto

EXAMPLES_DIR:=examples
SNAPSHOTS_DIR:=${BUILD_DIR}/snapshots

debug:
	cmake -B ${BUILD_DIR} ${CMAKE_DEBUG_FLAGS}
	make ${MAKE_FLAGS} -C ${BUILD_DIR} all
	cp -r ${EXAMPLES_DIR} ${BUILD_DIR}
	[ ! -d ${SNAPSHOTS_DIR} ] && mkdir -p ${SNAPSHOTS_DIR} || :

build: clean proto user-proto
	cmake -B ${BUILD_DIR}
	make ${MAKE_FLAGS} -C ${BUILD_DIR} all

abeille-raft: clean proto
	cmake -B ${BUILD_DIR} ${CMAKE_DEBUG_FLAGS}
	make ${MAKE_FLAGS} -C ${BUILD_DIR} abeille-raft

check: clean
	cmake -B ${BUILD_DIR} ${CMAKE_CHECK_FLAGS}
	scan-build make ${MAKE_FLAGS} -C ${BUILD_DIR} all

test:
	cmake -B ${BUILD_DIR} ${CMAKE_TEST_FLAGS}
	scan-build make ${MAKE_FLAGS} -C ${BUILD_DIR} all test

clean:
	rm -rf ${BUILD_DIR}

proto:
	protoc -I ${PROTO_SRC_DIR} --grpc_out=${PROTO_SRC_DIR} --plugin=protoc-gen-grpc=`which grpc_cpp_plugin` ${PROTO_SRC_DIR}/*.proto
	protoc -I ${PROTO_SRC_DIR} --cpp_out=${PROTO_SRC_DIR}  ${PROTO_SRC_DIR}/*.proto

	protoc -I ${USER_PROTO_SRC_DIR} --cpp_out=${USER_PROTO_SRC_DIR}  ${USER_PROTO_SRC_DIR}/*.proto
	
	protoc -I ${WORKER_PROTO_SRC_DIR} --cpp_out=${WORKER_PROTO_SRC_DIR}  ${WORKER_PROTO_SRC_DIR}/*.proto

docker:
	DOCKER_BUILDKIT=1 docker build -t abeille:latest .
