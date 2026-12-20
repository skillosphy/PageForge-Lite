#include "bplus_tree.h"
#include "buffer_pool.h"
#include "extendible_hash.h"
#include "ops_reader.h"
#include "sim_util.h"

#include <exception>
#include <iostream>
#include <memory>
#include <string>

namespace {

void PrintUsage(const char* prog) {
    std::cerr << "Usage: " << prog << " <ops_file> <hash|btree> <frames> <policy> [--dump]\n";
}

void RunHash(const std::vector<pageforge::IndexOp>& ops, pageforge::BufferPool& pool, bool dump) {
    pageforge::ExtendibleHash index([&pool, dump](int page_id, bool is_write) {
        if (dump) {
            std::cout << page_id << ' ' << (is_write ? 'W' : 'R') << '\n';
        }
        pool.Access(page_id, is_write);
    });

    for (const auto& op : ops) {
        switch (op.type) {
            case pageforge::OpType::kInsert:
                index.Insert(op.key);
                break;
            case pageforge::OpType::kGet:
                index.Get(op.key);
                break;
            case pageforge::OpType::kDelete:
                index.Delete(op.key);
                break;
            case pageforge::OpType::kScan:
                throw std::invalid_argument("Range scan (S) is not supported by the hash index");
        }
    }

    std::cout << "hash,"
              << index.GlobalDepth() << ','
              << index.NumBuckets() << ','
              << index.Splits() << ','
              << index.Doublings() << ','
              << index.GetsFound() << ','
              << index.Accesses() << '\n';
}

void RunBTree(const std::vector<pageforge::IndexOp>& ops, pageforge::BufferPool& pool, bool dump) {
    pageforge::BPlusTree index([&pool, dump](int page_id, bool is_write) {
        if (dump) {
            std::cout << page_id << ' ' << (is_write ? 'W' : 'R') << '\n';
        }
        pool.Access(page_id, is_write);
    });

    for (const auto& op : ops) {
        switch (op.type) {
            case pageforge::OpType::kInsert:
                index.Insert(op.key);
                break;
            case pageforge::OpType::kGet:
                index.Get(op.key);
                break;
            case pageforge::OpType::kDelete:
                index.Delete(op.key);
                break;
            case pageforge::OpType::kScan:
                index.Scan(op.key, op.hi);
                break;
        }
    }

    std::cout << "btree,"
              << index.Height() << ','
              << index.NumNodes() << ','
              << index.LeafSplits() << ','
              << index.InternalSplits() << ','
              << index.GetsFound() << ','
              << index.RangeKeys() << ','
              << index.Accesses() << '\n';
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 5 && argc != 6) {
        PrintUsage(argv[0]);
        return 1;
    }

    const std::string ops_path = argv[1];
    const std::string index_type = argv[2];
    const std::string frames_arg = argv[3];
    const std::string policy_name = argv[4];
    bool dump = false;
    if (argc == 6) {
        if (std::string(argv[5]) != "--dump") {
            PrintUsage(argv[0]);
            return 1;
        }
        dump = true;
    }

    try {
        const std::size_t frames = pageforge::ParseFrames(frames_arg);
        auto policy = pageforge::CreatePolicy(policy_name, frames);
        const auto ops = pageforge::ReadOpsFile(ops_path);
        pageforge::BufferPool pool(frames, std::move(policy));

        if (index_type == "hash") {
            RunHash(ops, pool, dump);
        } else if (index_type == "btree") {
            RunBTree(ops, pool, dump);
        } else {
            throw std::invalid_argument("Unknown index type: " + index_type);
        }

        pageforge::PrintPoolLine(std::cout, policy_name, pool);
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}
