// GA 权重训练器入口
// 命令行运行此程序，将以遗传算法自动搜索最优的 AI 权重
// 编译：cmake --build build --target ga_train
// 运行：./build/bin/ga_train
// 可选：./build/bin/ga_train --pop 100 --gen 200 --seed 42

#include "GATrainer.h"

#include <cstdint>
#include <ctime>
#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    GATrainerConfig config;
    config.populationSize    = 50;
    config.generations       = 100;
    config.gamesPerEvaluation = 5;
    config.tournamentSize    = 3;
    config.mutationRate      = 0.15f;
    config.mutationStrength  = 0.08f;
    config.crossoverRate     = 0.7f;

    uint32_t seed = static_cast<uint32_t>(std::time(nullptr));

    // 简单命令行解析
    for (int i = 1; i < argc - 1; i += 2)
    {
        std::string arg = argv[i];
        if (arg == "--pop")       config.populationSize = std::stoi(argv[i + 1]);
        else if (arg == "--gen")  config.generations = std::stoi(argv[i + 1]);
        else if (arg == "--games") config.gamesPerEvaluation = std::stoi(argv[i + 1]);
        else if (arg == "--mut")  config.mutationRate = std::stof(argv[i + 1]);
        else if (arg == "--seed") seed = static_cast<uint32_t>(std::stoull(argv[i + 1]));
    }

    GATrainer trainer(config, seed);
    GAWeights best = trainer.run();

    std::cout << "\nCopy these values into GAWeights.h:" << std::endl;
    std::cout << "    float aggregateHeight = " << best.aggregateHeight << "f;" << std::endl;
    std::cout << "    float completeLines   = " << best.completeLines << "f;" << std::endl;
    std::cout << "    float holes           = " << best.holes << "f;" << std::endl;
    std::cout << "    float bumpiness       = " << best.bumpiness << "f;" << std::endl;
    std::cout << "    float maxHeight       = " << best.maxHeight << "f;" << std::endl;
    std::cout << "    float wellDepth       = " << best.wellDepth << "f;" << std::endl;

    return 0;
}
