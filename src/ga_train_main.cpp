// GA 权重训练器入口（PD 六参数版）
// 编译：cmake --build build --target ga_train
// 运行：./build/bin/ga_train [--pop 100] [--gen 200] [--seed 42] [-o weights.txt]
//
// 输出：最优 PD6 权重写入指定 txt 文件（默认 ./data/pd_weights.txt）
// 游戏启动时会自动读取 ./data/pd_weights.txt 作为权重配置

#include "GATrainer.h"

#include <cstdint>
#include <ctime>
#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    GATrainerConfig config;
    std::string outputPath = "./data/pd_weights.txt";

    uint32_t seed = static_cast<uint32_t>(std::time(nullptr));

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--pop" && i + 1 < argc)
            config.populationSize = std::stoi(argv[++i]);
        else if (arg == "--gen" && i + 1 < argc)
            config.generations = std::stoi(argv[++i]);
        else if (arg == "--games" && i + 1 < argc)
            config.gamesPerEvaluation = std::stoi(argv[++i]);
        else if (arg == "--mut" && i + 1 < argc)
            config.mutationRate = std::stof(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc)
            seed = static_cast<uint32_t>(std::stoull(argv[++i]));
        else if (arg == "-o" && i + 1 < argc)
            outputPath = argv[++i];
        else if (arg == "--crossover" && i + 1 < argc)
            config.crossoverRate = std::stof(argv[++i]);
    }

    GATrainer trainer(config, seed);
    PDWeights best = trainer.run(outputPath);

    std::cout << "\nCopy these into your pd_weights.txt:" << std::endl;
    std::cout << "landingHeight = "  << best.landingHeight  << std::endl;
    std::cout << "erodedCells = "    << best.erodedCells    << std::endl;
    std::cout << "rowTransitions = " << best.rowTransitions << std::endl;
    std::cout << "colTransitions = " << best.colTransitions << std::endl;
    std::cout << "holes = "          << best.holes          << std::endl;
    std::cout << "wellSums = "       << best.wellSums       << std::endl;

    return 0;
}
