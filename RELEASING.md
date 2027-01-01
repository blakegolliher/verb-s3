# Releasing

GitHub builds the archive, but its runners have no RDMA NIC. So a release stays a draft until the exact
archive has passed on a real one.

1. Set the version in `CMakeLists.txt`. If a library in `packaging/versions.env` changed, update
   `THIRD_PARTY_NOTICES` too. Commit.
2. Make sure that the commit of libverb-s3 that `git submodule status` shows is on GitHub, because the workflow fetches
   it from there. Then tag and push: `git tag v0.5.0 && git push origin main v0.5.0`. The workflow builds the archive, checks it in
   clean containers, and creates a **draft** release.
3. On a host with a ConnectX NIC and a bucket with S3 over RDMA, check out the tag, and download the archive **from the
   draft** into that directory:
   ```bash
   git clone --recurse-submodules --branch v0.5.0 https://github.com/blakegolliher/verb-s3 && cd verb-s3
   gh release download v0.5.0 && sha256sum -c SHA256SUMS
   ```
4. Test that file where NVIDIA's libraries are not visible:
   ```bash
   packaging/test_on_nic.sh verb-s3-0.5.0-linux-x86_64.tar.gz s3://mybucket/test/
   ```
   It must end with `ALL PASSED`. It runs `check` on every server address, `bench --compare`, and the
   correctness tests. They need 10 GiB of space in `/tmp`, or in the directory that `TMPDIR` names.
5. Run what that script leaves out. The first test copies 10 GiB with the binary of the archive, and needs 30 GiB of
   space in the scratch directory. The others are built from the source, so they test the engine, but not the archive.
   For that, the host needs the packages that `scripts/setup.sh` names. Name all NICs, because each one has to refuse
   late access to a buffer:
   ```bash
   mkdir release && tar -xzf verb-s3-0.5.0-linux-x86_64.tar.gz -C release --strip-components=1
   tests/store.sh release/verb-s3 s3://mybucket/test /scratch/dir big
   cmake -S . -B build && cmake --build build -j --target buffers_test faults_test revoked_test soak_test
   build/faults_test s3://mybucket/test/ mlx5_0,mlx5_1
   build/revoked_test s3://mybucket/test/ mlx5_0,mlx5_1
   build/buffers_test s3://mybucket/test/ mlx5_0,mlx5_1
   build/soak_test s3://mybucket/test/ 600 mlx5_0,mlx5_1
   ```
6. Compare the throughput with the table in the README. Look into it if it is more than 3% lower.
7. Publish: `gh release edit v0.5.0 --draft=false`

If something fails, delete the draft and the tag, fix it, and start again with a new version number.

The tag says everything that it takes to rebuild the binary: it holds the source of the program, `packaging/`, and the
versions and checksums of OpenSSL and curl, and it names the commit of libverb-s3. The library itself is in its own
repository, and not in the source archives that GitHub makes of the tag. The C++ runtime of GCC comes from the packages of AlmaLinux 8. Their
versions are in the log of the job `archive`, at the start of the build.
