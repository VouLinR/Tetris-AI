#include "Tetris.h"
#define DELAYVALUE 0.5

// AI加速模式全局开关
bool Tetris::fastAI = true;

// PD权重文件路径
namespace
{
    const char *kWeightsFilePath = "./data/pd_weights.txt";
}

// 读取权重的辅助函数（带文件存在检查）
static PDWeights loadWeightsOrDefault()
{
    // 先尝试 fopen 快速检查文件是否存在
    FILE *fp = fopen(kWeightsFilePath, "r");
    if (!fp)
        return PDWeightsPreset::Dellacherie; // 文件不存在，用默认值
    fclose(fp);

    bool ok;
    PDWeights w = loadPDWeightsFromFile(kWeightsFilePath, ok);
    return ok ? w : PDWeightsPreset::Dellacherie;
}

// ============================================================================
// simulateRotate: 纯顺时针旋转（无墙踢），用于AI枚举旋转状态
// ============================================================================
std::vector<sf::Vector2i> Tetris::simulateRotate(
    const std::vector<sf::Vector2i> &sq)
{
    std::vector<sf::Vector2i> result = sq;
    // 以第一个单元格为旋转中心
    sf::Vector2i p = result[0];
    for (int i = 0; i < 4; i++)
    {
        int x = result[i].y - p.y; // 原Y差值 → 新X
        int y = result[i].x - p.x; // 原X差值 → 新Y
        result[i].x = p.x - x;     // 新X = 中心 - 新差值
        result[i].y = p.y + y;     // 新Y = 中心 + 新差值
    }
    return result;
}

// ============================================================================
// aiChoosePD: PD决策核心 —— 枚举所有旋转×所有列，选最优落点
// ============================================================================
void Tetris::aiChoosePD(int &outRotation, int &outX)
{
    // ---- 步骤1: 将当前方块坐标转换为舞台坐标（减去4行buffer）并保存 ----
    std::vector<sf::Vector2i> base(4);
    for (int i = 0; i < 4; i++)
    {
        base[i] = currentSquare[i];
        base[i].y -= 4; // Field坐标 → Stage坐标
    }

    // ---- 步骤2: 准备舞台棋盘（Field[4..23] → stage[0..19]） ----
    int stageField[PD_STAGE_HEIGHT][PD_STAGE_WIDTH] = {0};
    for (int r = 0; r < PD_STAGE_HEIGHT; r++)
    {
        for (int c = 0; c < PD_STAGE_WIDTH; c++)
        {
            stageField[r][c] = Field[r + 4][c] ? 1 : 0;
        }
    }

    double bestScore = -1e30;
    int bestRot = 0, bestCol = 0;

    // ---- 步骤3: 枚举4种旋转 × 10个列位置 ----
    for (int rot = 0; rot < 4; rot++)
    {
        // 生成rot次旋转后的方块坐标
        std::vector<sf::Vector2i> rotSq = base;
        for (int r = 0; r < rot; r++)
        {
            rotSq = simulateRotate(rotSq);
        }

        // 找到当前旋转形状的最小X坐标（用于水平对齐）
        int minX = rotSq[0].x;
        for (auto &b : rotSq)
            if (b.x < minX)
                minX = b.x;

        // 枚举所有可能的列偏移
        for (int col = 0; col < PD_STAGE_WIDTH; col++)
        {
            std::vector<sf::Vector2i> cand = rotSq;
            int dx = col - minX;
            bool oob = false;
            for (auto &b : cand)
            {
                b.x += dx;
                if (b.x < 0 || b.x >= PD_STAGE_WIDTH)
                {
                    oob = true;
                    break;
                }
            }
            if (oob)
                continue; // 越界，跳过

            // 模拟落块 + 消行
            SimulationResult sr = simulateLockPD(cand, stageField);
            if (!sr.valid)
                continue; // 非法落点，跳过

            // PD评估
            double score = evalPD(sr, PDW);
            if (score > bestScore)
            {
                bestScore = score;
                bestRot = rot;
                bestCol = col;
            }
        }
    }

    // ---- 步骤4: 返回最优旋转次数和目标列 ----
    outRotation = bestRot;
    outX = bestCol;
}

// ============================================================================
// consumeIntent: 将InputIntent翻译为本帧内部控制标志
// ============================================================================
void Tetris::consumeIntent()
{
    // 硬降优先：取消其他本帧输入，只执行硬降
    if (intent.hardDrop)
    {
        isHardDrop = true;
        intent.hardDrop = false;
        intent.moveX = 0;
        intent.softDrop = false;
        intent.rotateDir = 0;
    }

    // 软降：控制当前帧的 delay
    if (intent.softDrop)
    {
        delay = DELAYVALUE / 10;
    }
    else
    {
        delay = DELAYVALUE;
    }

    // 水平移动：保持按下即持续移动
    dx = intent.moveX;

    // 旋转（一次性消费）
    if (intent.rotateDir != 0 && currentShapeNum != shapeO)
    {
        isRotate = true;
        intent.rotateDir = 0;
    }

    // Hold交换（一次性消费）
    if (intent.hold)
    {
        isHold = true;
        intent.hold = false;
    }
}

Tetris::Tetris()
    : tTiles(), tBackground(), tButtons(), tNum(), tTimer(), tCounter(), tGameOver(),
      sBackground(tBackground), sTiles(tTiles), sButtons(tButtons), sNum(tNum), sTimer(tTimer), sCounter(tCounter), sGameOver(tGameOver)
{
}

Tetris::~Tetris()
{
}

void Tetris::Initial(Texture *tex, RenderWindow *w)
{
    window = w;
    // tTiles = tex;
    tTiles = *tex; // 将方块的纹理传给Tetris对象
    dx = 0;        // X方向偏移量
    score = 0;
    isGameOver = false;
    isRotate = false;     // 是否旋转
    isHold = false;       // 是否有hold块图形
    isHardDrop = false;   // 是否硬降
    newShapeFlag = false; // 初始化时候做第一次生成，后面有条件控制生成
    animationFlag = true; // 动画开启,由游戏是否开始决定
    animationCtrlValue = 1.0;
    currentColorNum = 1; // 色块的颜色
    timer = 0;
    delay = DELAYVALUE; // 下落的速度，
    b7Int = 0;

    if (role == rolePLAYER1)
    {
        mCornPoint = {P1_FIELD_CORNER_X, P1_FIELD_CORNER_Y};
        nextSquareCornPoint = {P1_NXET_CORNER_X, P1_NXET_CORNER_Y};
    }
    if (role == rolePLAYER2)
    {
        mCornPoint = {P2_FIELD_CORNER_X, P2_FIELD_CORNER_Y};
        nextSquareCornPoint = {P2_NXET_CORNER_X, P2_NXET_CORNER_Y};
    }
    holdSquareCornPoint = {HOLD_CORNER_X, HOLD_CORNER_Y};
    // sTiles.setTexture(*tTiles);
    sTiles.setTexture(tTiles, true);
    // sTiles.scale(1.75,1.75);

    // 初始化方块图形
    currentColorNum = 1 + rand() % 7;
    currentShapeNum = rand() % 7;

    // 更新下个方块图形
    nextcolorNum = 1 + rand() % 7;
    nextShapeNum = rand() % 7;

    holdShapeNum = 10; // 游戏初始时候，hold区的图形设置一个异常值

    for (int i = 0; i < 4; i++)
    {
        currentSquare[i].x = Figures[currentShapeNum][i] % 2 + FIELD_WIDTH / 2;
        currentSquare[i].y = Figures[currentShapeNum][i] / 2;
        nextSquare[i].x = Figures[nextShapeNum][i] % 2;
        nextSquare[i].y = Figures[nextShapeNum][i] / 2;

        animationRow[i] = 99; // 要播放动画的行数, 99为异常值，表待定的意思
    }

    for (int i = 0; i < FIELD_HEIGHT; i++)
    {
        for (int j = 0; j < FIELD_WIDTH; j++)
        {
            Field[i][j] = 0;
        }
    }

    bool load = false;
    // 读取txt中的权重参数
    auto t = loadPDWeightsFromFile("data/pd_weights.txt", load);
    PDW.colTransitions = t.colTransitions;
    PDW.erodedCells = t.erodedCells;
    PDW.holes = t.holes;
    PDW.landingHeight = t.landingHeight;
    PDW.rowTransitions = t.rowTransitions;
    PDW.wellSums = t.wellSums;
    if(!load)
    {
        std::cout << "Failed to load PD weights from file. Using default Dellacherie weights." << std::endl;
    }
    else{
        std::cout << "Successfully loaded PD weights from file." << std::endl;
    }
}

// 兼容旧接口（inline 定义在头文件中，此处保留用于旧链接兼容）

void Tetris::lockCurrentPiece()
{
    for (int i = 0; i < 4; ++i)
    {
        if (currentSquare[i].y >= 0 && currentSquare[i].y < FIELD_HEIGHT && currentSquare[i].x >= 0 && currentSquare[i].x < FIELD_WIDTH)
            Field[currentSquare[i].y][currentSquare[i].x] = currentColorNum;
    }
    newShapeFlag = true;
}
void Tetris::Input(const std::optional<sf::Event> &event)
{
    // AI托管模式下，跳过手动按键输入
    if (useAI)
        return;

    if (!event)
        return;

    if (role == rolePLAYER1) // 玩家1的按键响应
    {
        if (const auto *keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            if (keyPressed->scancode == sf::Keyboard::Scancode::W)
                if (currentShapeNum != shapeO)
                    isRotate = true;
            if (keyPressed->scancode == sf::Keyboard::Scancode::A)
                dx = -1;
            else if (keyPressed->scancode == sf::Keyboard::Scancode::D)
                dx = 1;
            if (keyPressed->scancode == sf::Keyboard::Scancode::S)
                delay = DELAYVALUE / 10;
        }
        if (const auto *keyReleased = event->getIf<sf::Event::KeyReleased>())
        {
            if (keyReleased->scancode == sf::Keyboard::Scancode::Space)
                isHardDrop = true;
            if (keyReleased->scancode == sf::Keyboard::Scancode::LControl)
                isHold = true;
            if (keyReleased->scancode == sf::Keyboard::Scancode::A || keyReleased->scancode == sf::Keyboard::Scancode::D)
                dx = 0; // 水平移动
            if (keyReleased->scancode == sf::Keyboard::Scancode::S)
                delay = DELAYVALUE; // 时间响应间隔变大，方块下降速度变慢
        }
        // if (Keyboard::isKeyPressed(Keyboard::Scancode::S)) 	delay = 0.05;
    }
    if (role == rolePLAYER2) // 玩家2的按键响应
    {
        if (const auto *keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            if (keyPressed->scancode == sf::Keyboard::Scancode::Up)
                if (currentShapeNum != shapeO)
                    isRotate = true;
            if (keyPressed->scancode == sf::Keyboard::Scancode::Left)
                dx = -1;
            else if (keyPressed->scancode == sf::Keyboard::Scancode::Right)
                dx = 1;
            if (keyPressed->scancode == sf::Keyboard::Scancode::Down)
                delay = DELAYVALUE / 10;
        }
        if (const auto *keyReleased = event->getIf<sf::Event::KeyReleased>())
        {
            if (keyReleased->scancode == sf::Keyboard::Scancode::Enter)
                isHardDrop = true;
            if (keyReleased->scancode == sf::Keyboard::Scancode::RControl)
                isHold = true;
            if (keyReleased->scancode == sf::Keyboard::Scancode::Left || keyReleased->scancode == sf::Keyboard::Scancode::Right)
                dx = 0; // 水平移动
            if (keyReleased->scancode == sf::Keyboard::Scancode::Down)
                delay = DELAYVALUE; // 时间响应间隔变大，方块下降速度变慢
        }
        // if (Keyboard::isKeyPressed(Keyboard::Scancode::Down)) delay = 0.05;
    }
}

void Tetris::traditonLogic()
{
    // hold方块图形
    if (isHold)
    {
        holdFunc();
        isHold = false;
    }
    //// <- 水平Move -> ///
    xMove();

    //////Rotate//////
    if (isRotate)
    {
        rotateFunc();
        isRotate = false;
    }

    slowLoading();
    ///////Tick下落//////
    if (timer > delay)
    {
        yMove();
        timer = 0;
    }

    shadow();

    if (isHardDrop)
    {
        hardDropFunc();
        isHardDrop = false;
    }
}
void Tetris::Logic()
{
    // ==================== AI规划：新方块出现时，调用PD决策 ====================
    if (useAI && !aiPlanning && !animationFlag && !newShapeFlag)
    {
        int bestRot, bestCol;
        aiChoosePD(bestRot, bestCol);
        aiRotLeft = bestRot;
        aiTargetCol = bestCol;
        aiPlanning = true;
    }

    // ==================== AI执行：按计划 → 旋转 → 平移 → 硬降 ====================
    if (useAI && aiPlanning)
    {
        if (fastAI)
        {
            // 快速模式：一帧内执行完所有动作（旋转→移动→硬降）
            int safety = 0;
            while (!animationFlag && !newShapeFlag && safety++ < 200)
            {
                if (aiRotLeft > 0)
                {
                    intent.rotateDir = 1;
                    aiRotLeft--;
                }
                else
                {
                    int minX = currentSquare[0].x;
                    for (int i = 1; i < 4; ++i)
                        if (currentSquare[i].x < minX)
                            minX = currentSquare[i].x;

                    if (minX < aiTargetCol)
                    {
                        intent.moveX = 1;
                    }
                    else if (minX > aiTargetCol)
                    {
                        intent.moveX = -1;
                    }
                    else
                    {
                        intent.hardDrop = true;
                        aiPlanning = false; // 本轮规划执行完毕
                    }
                }

                consumeIntent();
                timer = delay + 1.0f;
                traditonLogic();

                if (animationFlag || newShapeFlag)
                    break;
            }
        }
        else
        {
            // 常速模式：每帧只执行一步（方便观察AI思考过程）
            if (aiRotLeft > 0)
            {
                intent.rotateDir = 1;
                aiRotLeft--;
            }
            else
            {
                int minX = currentSquare[0].x;
                for (int i = 1; i < 4; ++i)
                    if (currentSquare[i].x < minX)
                        minX = currentSquare[i].x;

                if (minX < aiTargetCol)
                {
                    intent.moveX = 1;
                }
                else if (minX > aiTargetCol)
                {
                    intent.moveX = -1;
                }
                else
                {
                    intent.hardDrop = true;
                    aiPlanning = false;
                }
            }
        }
    }

    // ==================== 消费意图并执行传统逻辑 ====================
    // AI 模式下由 consumeIntent 驱动；手动模式下靠 Input() 设置的 dx/isRotate 等标志
    if (useAI && !animationFlag)
    {
        consumeIntent();
    }

    if (!animationFlag)
    {
        traditonLogic();
    }

    // ==================== 新方块生成 / 消行动画 ====================
    if (newShapeFlag)
    {
        if (animationFlag == false)
        {
            ///////check lines//////////
            checkLine();
            if (isGameOver == false && animationFlag == false)
                newShapeFunc(); // 落地应该就要生成新的方块;  图形生成函数里面再更新Flag的状态
            isWin();
        }
        else
        {
            animationCtrlValue -= 0.1;
            if (animationCtrlValue < 0)
            {
                animationFlag = false;
                animationCtrlValue = 1.0;

                for (int i = 0; i < 4; i++)
                {
                    animationRow[i] = -1;
                }
                clearLine();
                newShapeFunc();
            }
        }
    }
}
void Tetris::isWin()
{
    // 原本应该用碰撞检测来做结束判断，但此处，两方块位置有一不为零，游戏即结束
    // if(!hitTest())
    for (int i = 0; i < FIELD_WIDTH; i++)
    {
        if (Field[4][i])
            isGameOver = true;
    }
}
void Tetris::Draw()
{
    if (animationFlag == false) // 动画管控
    {
        // 绘制Shadow的方块
        for (int i = 0; i < 4; i++)
        {
            if (shadowSquare[i].y > 3) // 进入第五行后才显示，避免舞台外部显示shadow的问题
            {
                sTiles.setTextureRect(IntRect({currentColorNum * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
                sTiles.setPosition({static_cast<float>(shadowSquare[i].x * GRIDSIZE), static_cast<float>(shadowSquare[i].y * GRIDSIZE)});
                sTiles.setColor(Color(50, 50, 50, 255));                                           // 设置阴影的颜色
                sTiles.move({static_cast<float>(mCornPoint.x), static_cast<float>(mCornPoint.y)}); // offset
                window->draw(sTiles);
                sTiles.setColor(Color(255, 255, 255, 255)); // 颜色改回原色
            }
        }
        // 绘制活动的方块；；绘制的顺序调整到前面，想想为什么呢？

        for (int i = 0; i < 4; i++)
        {
            if (currentSquare[i].y > 3) // 进入第五行后才显示，即进入舞台界面才显示
            {
                sTiles.setTextureRect(IntRect({currentColorNum * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
                sTiles.setPosition({static_cast<float>(currentSquare[i].x * GRIDSIZE), static_cast<float>(currentSquare[i].y * GRIDSIZE)});
                sTiles.move({static_cast<float>(mCornPoint.x), static_cast<float>(mCornPoint.y)}); // offset
                window->draw(sTiles);
            }
        }
    }

    // 绘制固定的方块
    for (int i = 4; i < FIELD_HEIGHT; i++)
        if (i == animationRow[0] || i == animationRow[1] || i == animationRow[2] || i == animationRow[3])
            animationFunc(i); // 遇到动画行的时候，执行特效动画
        else
            for (int j = 0; j < FIELD_WIDTH; j++)
            {
                if (Field[i][j] == 0)
                    continue;
                sTiles.setTextureRect(IntRect({Field[i][j] * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
                sTiles.setPosition({static_cast<float>(j * GRIDSIZE), static_cast<float>(i * GRIDSIZE)});
                sTiles.move({static_cast<float>(mCornPoint.x), static_cast<float>(mCornPoint.y)}); // offset
                // animationFlag = false;
                window->draw(sTiles);
            }
    // 绘制Next区的方块
    for (int i = 0; i < 4; i++)
    {
        sTiles.setTextureRect(IntRect({nextcolorNum * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
        sTiles.setPosition({static_cast<float>(nextSquare[i].x * GRIDSIZE), static_cast<float>(nextSquare[i].y * GRIDSIZE)});
        sTiles.move({static_cast<float>(nextSquareCornPoint.x), static_cast<float>(nextSquareCornPoint.y)}); // offset
        window->draw(sTiles);
    }
    // 绘制Hold区的方块
    if (holdShapeNum < 8) // hold区图形正常时候进行绘制
        for (int i = 0; i < 4; i++)
        {
            sTiles.setTextureRect(IntRect({holdcolorNum * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
            sTiles.setPosition({static_cast<float>(holdSquare[i].x * GRIDSIZE), static_cast<float>(holdSquare[i].y * GRIDSIZE)});
            sTiles.move({static_cast<float>(holdSquareCornPoint.x), static_cast<float>(holdSquareCornPoint.y)}); // offset
            window->draw(sTiles);
        }
}

bool Tetris::hitTest()
{
    for (int i = 0; i < 4; i++)
        if (currentSquare[i].x < 0 || currentSquare[i].x >= FIELD_WIDTH || currentSquare[i].y >= FIELD_HEIGHT)
            return false;
        else if (Field[currentSquare[i].y][currentSquare[i].x])
            return false;

    return true;
}
int Tetris::Bag7()
{
    int num;
    srand(time(NULL));
    num = rand() % 7;
    b7array[b7Int] = num;

    for (int i = 0; i < b7Int; i++)
    {
        if (b7array[i] == num)
        {
            i = -1; // i++后归零，数组重新遍历
            num = rand() % 7;
        }
    }
    b7array[b7Int] = num;

    b7Int++;
    if (b7Int == 7)
    {
        b7Int = 0;
        for (int i = 0; i < 7; i++)
            b7array[i] = 0;
    }
    return num;
}
void Tetris::xMove()
{
    for (int i = 0; i < 4; i++)
    {
        tempSquare[i] = currentSquare[i];
        currentSquare[i].x += dx;
    }
    dx = 0;

    if (!hitTest()) // 如果撞上了
        for (int i = 0; i < 4; i++)
            currentSquare[i] = tempSquare[i]; // 到左右的边界，不能移出边界
}
void Tetris::slowLoading() // 底部缓冲
{
    for (int i = 0; i < 4; i++)
    {
        tempSquare[i] = currentSquare[i];
        currentSquare[i].y += 1;
    }

    if (!hitTest()) // 如果撞上了
    {
        delay = DELAYVALUE * 2;
    }
    for (int i = 0; i < 4; i++)
        currentSquare[i] = tempSquare[i];
}
void Tetris::shadow()
{
    for (int i = 0; i < 4; i++)
    {
        shadowSquare[i] = currentSquare[i];
    }
    for (int j = 0; j < FIELD_HEIGHT; j++) // 一直下落
    {
        for (int i = 0; i < 4; i++)
        {
            currentSquare[i].y += 1;
        }
        if (!hitTest()) // 如果撞上了
        {
            for (int i = 0; i < 4; i++) // 到底了，返回上一次位置
            {
                currentSquare[i].y -= 1;
            }
            break;
        }
    }
    for (int i = 0; i < 4; i++)
    {
        tempSquare[i] = currentSquare[i];
        currentSquare[i] = shadowSquare[i];
        shadowSquare[i] = tempSquare[i];
    }
}
void Tetris::hardDropFunc()
{
    for (int i = 0; i < 4; i++)
    {
        currentSquare[i] = shadowSquare[i];
    }
}

void Tetris::yMove()
{
    for (int i = 0; i < 4; i++)
    {
        tempSquare[i] = currentSquare[i];
        currentSquare[i].y += 1;
    }

    if (!hitTest()) // 如果撞上了
    {
        for (int i = 0; i < 4; i++)
            Field[tempSquare[i].y][tempSquare[i].x] = currentColorNum;
        // newShape();//由于动画管理的需要，此处进行了代码封装，并移到外部，等动画结束后再new新的图形。
        newShapeFlag = true; // 撞上了就要有新的图形生成
    }
}
void Tetris::rotateFunc()
{
    int originalHeight = currentSquare[0].y;
    for (int j = 0; j < 4; j++) // wall kick 中心偏移
    {
        Vector2i p = currentSquare[j]; // 设置旋转中心点
        for (int i = 0; i < 4; i++)
        {                                     // 顺时针旋转90度
            int x = currentSquare[i].y - p.y; // 原Y方向距离中心点的差值，作为新的差值，传递给X方向
            int y = currentSquare[i].x - p.x; // 原X方向距离中心点的差值，作为新的差值，传递给Y方向
            currentSquare[i].x = p.x - x;     // 新坐标X=中心点坐标-新的X方向差值
            currentSquare[i].y = p.y + y;     // 新坐标Y=中心点坐标+新的Y方向差值
        }
        if (!hitTest()) // 如果撞上了
            for (int i = 0; i < 4; i++)
                currentSquare[i] = tempSquare[i];
        else
        {
            int detaY = 0;
            detaY = currentSquare[0].y - originalHeight; // 新重心与原重心的高度差
            if (detaY != 0)
                for (int i = 0; i < 4; i++)
                { // 高度差修正
                    currentSquare[i].y -= detaY;
                }
            /*if(currentShapeNum != shapeT)
                if (j != 0)	//如果中心发生偏移，则切换中心。头文件的预设值按中心的潜在可能做了排序
                {
                    p = currentSquare[0];
                    currentSquare[0] = currentSquare[1];
                    currentSquare[1] = p;
                }*/
            break; //	结束循环
        }
    }
}
void Tetris::holdFunc()
{
    Vector2i backUpSquare[4];
    tempcolorNum = holdcolorNum;
    tempShapeNum = holdShapeNum;

    holdcolorNum = currentColorNum;
    holdShapeNum = currentShapeNum;

    for (int i = 0; i < 4; i++)
    {
        holdSquare[i].x = Figures[holdShapeNum][i] % 2;
        holdSquare[i].y = Figures[holdShapeNum][i] / 2;
        tempSquare[i].x = Figures[tempShapeNum][i] % 2;
        tempSquare[i].y = Figures[tempShapeNum][i] / 2;
        backUpSquare[i] = currentSquare[i];
    }

    if (tempShapeNum > 8) // hold区图形的异常值表示hold区为空的状态，所以要从Next区取值
    {                     // 如果原hold区为空，则当前图形从Next取
        newShapeFunc();   // 此处代码进行了封装20191122李仕
    }
    else // 当前图形取原来hold图形的值，既发生交换
    {
        currentColorNum = tempcolorNum;
        currentShapeNum = tempShapeNum;
        // 从hold区置换过来的方块图形，在舞台上坐标的计算。
        int minCurrentX = currentSquare[0].x,
            minCurrentY = currentSquare[0].y,
            minTempX = tempSquare[0].x,
            minTempY = tempSquare[0].y;
        int dx, dy;
        for (int i = 1; i < 4; i++)
        {
            if (currentSquare[i].x < minCurrentX)
                minCurrentX = currentSquare[i].x;
            if (currentSquare[i].y < minCurrentY)
                minCurrentY = currentSquare[i].y;
            if (tempSquare[i].x < minTempX)
                minTempX = tempSquare[i].x;
            if (tempSquare[i].y < minTempY)
                minTempY = tempSquare[i].y;
        }
        dx = minCurrentX - minTempX;
        dy = minCurrentY - minTempY;
        for (int i = 0; i < 4; i++)
        {
            currentSquare[i].x = tempSquare[i].x + dx;
            currentSquare[i].y = tempSquare[i].y + dy;
            holdSquare[i].x = Figures[holdShapeNum][i] % 2;
            holdSquare[i].y = Figures[holdShapeNum][i] / 2;
        }
    }

    if (!hitTest()) // 如果撞上了
    {
        holdcolorNum = tempcolorNum;
        holdShapeNum = tempShapeNum;

        for (int i = 0; i < 4; i++)
        {
            currentSquare[i] = backUpSquare[i]; //
        }
    }
}
void Tetris::clearLine()
{
    int k = FIELD_HEIGHT - 1;
    for (int i = FIELD_HEIGHT - 1; i > 0; i--)
    {
        int xCount = 0;
        for (int j = 0; j < FIELD_WIDTH; j++)
        {
            if (Field[i][j])
                xCount++;
            Field[k][j] = Field[i][j]; // 下降
        }
        if (xCount < FIELD_WIDTH)
            k--;
    }
}
void Tetris::checkLine()
{
    int k = FIELD_HEIGHT - 1;
    int yCount = 0;
    for (int i = FIELD_HEIGHT - 1; i > 0; i--)
    {
        int xCount = 0;
        for (int j = 0; j < FIELD_WIDTH; j++)
        {
            if (Field[i][j])
                xCount++;
            // Field[k][j] = Field[i][j];//下降
        }
        if (xCount < FIELD_WIDTH)
            k--;
        else
        {
            animationRow[yCount] = i; // 要播放动画的行数
            yCount++;
            animationFlag = true;
        }
    }
    switch (yCount)
    {
    case 1:
        score += 10;
        break;
    case 2:
        score += 30;
        break;
    case 3:
        score += 60;
        break;
    case 4:
        score += 100;
        break;
    }
    // 得分后的动画策略
    // ①尽量不要去
}
void Tetris::newShapeFunc()
{
    // 取下个方块图形
    currentColorNum = nextcolorNum;
    currentShapeNum = nextShapeNum;

    // 更新下个方块图形
    nextcolorNum = 1 + rand() % 7;
    nextShapeNum = Bag7();

    for (int i = 0; i < 4; i++)
    {
        currentSquare[i] = nextSquare[i]; // 当前块更新
        currentSquare[i].x = currentSquare[i].x + FIELD_WIDTH / 2;
        nextSquare[i].x = Figures[nextShapeNum][i] % 2;
        nextSquare[i].y = Figures[nextShapeNum][i] / 2;
    }

    shadow();

    newShapeFlag = false; // 这样下次才能再进来

    for (int i = 0; i < 4; i++)
        animationRow[i] = 99; // 本来应该动画播放完之后就清零，但容易造成框架结构混乱；这里99为异常值，表待定的意思
}
void Tetris::animationFunc(int i)
{
    Vector2f p;
    sTiles.scale({animationCtrlValue, animationCtrlValue});
    p = sTiles.getOrigin();
    sTiles.setOrigin({GRIDSIZE / 2, GRIDSIZE / 2});
    sTiles.rotate(sf::degrees(360 * animationCtrlValue));
    for (int j = 0; j < FIELD_WIDTH; j++)
    {
        if (Field[i][j] == 0)
            continue;
        sTiles.setTextureRect(IntRect({Field[i][j] * GRIDSIZE, 0}, {GRIDSIZE, GRIDSIZE}));
        sTiles.setPosition({static_cast<float>(j * GRIDSIZE), static_cast<float>(i * GRIDSIZE)});
        sTiles.move({static_cast<float>(mCornPoint.x + GRIDSIZE / 2), static_cast<float>(mCornPoint.y + GRIDSIZE / 2)}); // offset
        // 让方块旋转并缩小
        window->draw(sTiles);
    }
    sTiles.scale({static_cast<float>(1.0 / animationCtrlValue), static_cast<float>(1.0 / animationCtrlValue)});
    sTiles.rotate(sf::degrees(-360 * animationCtrlValue));
    sTiles.setOrigin(p);
}