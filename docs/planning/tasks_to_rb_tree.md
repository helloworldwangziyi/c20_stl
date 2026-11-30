# 从 vector::insert 到红黑树：90 步逐任务执行手册

> 一句话定位：以当前真实代码为起点，用 90 个可独立实现、测试、提交的小任务，走到红黑树，并用 map/set 验证它。

## 1. 基线与适用范围

### 1.1 当前基线（不是假设）

- 项目：`/home/wzy/project/cpp20-stl`。
- 起点提交：`3ee49c4ba7ef42438f754727c399b5e5c82180a3`，`feat(vector): 完成尾部左值插入及异常回滚`。
- 工具链：GCC 13.3.0、CMake 3.28.3、Ninja 1.11.1、C++20。
- 已完成：type_traits、memory、util、iterator，以及 vector 的多数构造、容量、尾部操作和访问接口。
- 当前未完成：`insert` 的非尾部路径、右值重载以及后续组件。
- 当前构建并不全绿：`tests/test_vector.cpp:1716` 的 `pop_back` `noexcept` 对照断言失败；`vector.hpp` 还存在 `insert` 非 void 函数缺少返回的警告。因此 V00 是强制第一步，不能跳过。

### 1.2 终点

主任务到 R20 结束，共 90 项：

| 阶段 | 编号 | 目标 | 参考净投入 |
|---|---|---|---|
| 基线与 vector 收尾 | V00–V15 | 完成修改器、反向迭代和比较，形成首个完整容器 | 24–36 h |
| algobase | A01–A06 | 建立复制、填充、比较和查找基础设施 | 6–10 h |
| list | L01–L16 | 哨兵双向链表、稳定迭代器、排序与拼接 | 24–36 h |
| deque | D01–D12 | 分段连续存储、跨块随机访问、中部修改 | 28–42 h |
| 适配器与堆 | Q01–Q08 | stack、queue、heap 算法、priority_queue | 10–16 h |
| hashtable | H01–H12 | 开链哈希及 unordered_set/map | 22–34 h |
| rb_tree | R01–R20 | 插入、删除、迭代器、性质验证及 set/map | 45–68 h |

合计约 159–242 小时。时间只用于安排学习节奏，不作为赶工指标；异常安全和随机测试不通过时，应增加时间而不是缩减验收。

`multimap`、`multiset`、完整集合算法和 basic_string 不在本手册主线内；它们是红黑树之后的扩展，不影响本手册毕业。

## 2. 每项任务的统一完成定义

每项任务必须同时满足以下条件，缺一项都不能在 roadmap 上勾选：

1. **实现**：自己写实现，不复制 MyTinySTL 或 libstdc++ 源码；参考资料只用于理解目录和语义。
2. **接口对照**：返回类型、引用/const、必要的 `noexcept` 用 `static_assert` 与 `std` 对照。
3. **行为对照**：同一场景一边操作 `c20_stl`，一边操作 `std`，严禁拿自己的两个结果互比。
4. **生命周期**：涉及裸内存或节点的任务，构造/析构/存活计数必须对账。
5. **异常安全**：涉及分配、拷贝、移动、哈希或比较的任务，按本文要求注入异常。
6. **全量测试**：先跑本模块，再跑全量 `ctest`，不能以“旧测试无关”为理由跳过。
7. **文档**：同步 roadmap；形成新概念时，在 `docs/knowledge/` 增加“一句话定位 + 编号小节 + 代码实证”的笔记。
8. **提交**：一个 trait 或一个操作完成即提交，提交信息采用 Conventional Commits。

预期提交粒度可以在一个任务内拆成测试、实现两次提交，但不能把“只写接口且行为未完成”的提交标记为毕业。

## 3. 可复现工作流

### 3.1 每次开始

```bash
cd /home/wzy/project/cpp20-stl
git status --short
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

预期：开始前工作区无意外改动；除 V00 记录的基线问题外，每个新任务都必须从全绿状态开始。若失败，先修复回归，不叠新功能。

### 3.2 模块快速反馈

```bash
# vector；其他阶段替换目标名
cmake --build build --target c20_test_vector
./build/c20_test_vector
ctest --test-dir build --output-on-failure
```

后续新模块分别使用 `c20_test_list`、`c20_test_deque`、`c20_test_adapter`、`c20_test_hashtable`、`c20_test_tree`。新增目标时同步修改 `CMakeLists.txt` 的 `TEST_SOURCES`，先让空测试可构建，再填场景。

### 3.3 阶段毕业时的 ASan/UBSan 复验

```bash
cmake -S . -B /tmp/c20-stl-asan-build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build /tmp/c20-stl-asan-build --parallel
ctest --test-dir /tmp/c20-stl-asan-build --output-on-failure
```

预期：无越界、use-after-free、double-free、未定义行为和内存泄漏。构建目录放在 `/tmp`，不污染仓库。

### 3.4 每项任务收尾

```bash
git diff --check
git status --short
# 审阅改动后，按任务书建议提交；不要暂存 build 或临时实验文件
```

探索性语法实验放 `/tmp`，不进仓库。测试名采用 `test_<组件>_<操作>_<场景>`，让失败能直接定位到任务编号。

## 4. 通用测试语言与预期口径

- **元素相同**：顺序容器逐项与 `std` 对照；无序容器排序后或使用键值集合对照，不能比较桶顺序。
- **容量相同**：只有标准明确保证时才比较；`shrink_to_fit`、unordered 桶数、deque 块数不能要求与 `std` 完全一致。
- **迭代器相同**：比较解引用和遍历结果；失效规则只验证标准保证，不模仿某个 libstdc++ 版本的偶然行为。
- **异常相同**：比较是否抛异常及异常后的标准保证，不要求异常文本或分配次数与 `std` 一致。
- **复杂度**：用比较、构造或分配计数验证量级，不使用不稳定的墙上时间作为单元测试断言。
- **未定义行为**：空容器 `front/back/pop`、失效迭代器、`end()` 解引用等不作为正常运行测试；文档标注前置条件即可。

---

# 第一阶段：基线与 vector 收尾（V00–V15）

## V00 恢复可编译、全绿的基线

- **目标**：修复当前 `pop_back` 接口对照失败，恢复可信起点。预计 0.5–1 h。
- **契约**：`pop_back()` 返回 `void`，其 `noexcept` 表达式与当前 `std::vector<T>::pop_back()` 一致；不改变已有元素行为和容量。
- **注意点**：先读标准声明和现有测试，再改接口；不能删除或放宽 `tests/test_vector.cpp:1716` 的断言。`insert` 缺少返回的警告记录为 V01/V02 的必修项，本任务不允许用随意 `return nullptr` 掩盖。
- **测试与预期**：`test_vector_pop_back_interface` 的返回类型和 `noexcept` 静态断言通过；既有 7 个测试目标构建成功，`ctest` 7/7 全绿。
- **完成物**：最小接口修复、roadmap 基线记录；提交建议 `fix(vector): align pop_back noexcept with std`。

## V01 左值 insert：容量充足的中部与头部插入

- **目标**：补齐 `insert(const_iterator, const T&)` 的非扩容路径。预计 1.5–2.5 h。
- **契约**：`[a,b,c,d]` 在下标 2 插入 `x` 后为 `[a,b,x,c,d]`，返回指向 `x` 的迭代器，`size+1`、`capacity` 不变；在 `begin` 插入同理。
- **注意点**：从尾向头搬移，避免覆盖未处理元素；只析构真实对象。必须处理 `value` 引用本容器元素的情况，例如 `v.insert(v.begin()+1, v[0])`，搬移前先保护别名值。
- **测试与预期**：头部、中部、已有尾部、单元素、自引用、预留容量分支均与 `std::vector` 元素和返回位置一致；构造/析构对账，容量不变；拷贝或移动赋值抛异常时对象可析构且容器满足承诺的异常保证。
- **完成物**：实现和 `test_vector_insert_lvalue_middle_*`；提交建议 `feat(vector): support lvalue insert without reallocation`。

## V02 左值 insert：重新分配与分段异常回滚

- **目标**：完成中部插入的扩容路径，消除非 void 路径缺返回。预计 2–3 h。
- **契约**：满容量 `[a,b]` 在下标 1 插入 `x` 后得到 `[a,x,b]`；新缓冲区包含旧前缀、新元素、旧后缀，返回新元素迭代器。
- **注意点**：保存位置下标，不能用旧指针计算新结果；若 `value` 引用旧元素，先构造新元素再迁移旧区间。分别跟踪新前缀和旧后缀的构造终点，任何阶段失败都只回滚已构造对象并释放新缓冲区。
- **测试与预期**：头部/中部/尾部扩容、空容器、自引用、MoveOnly 分支；分别让新元素、前缀第 N 个、后缀第 N 个构造抛出，原容器保持不变且无泄漏；容量增长溢出抛 `length_error`；编译不再出现缺返回警告。
- **完成物**：分段回滚测试和实现；提交建议 `feat(vector): support lvalue insert with reallocation`。

## V03 右值 insert 与 MoveOnly

- **目标**：实现 `insert(const_iterator, T&&)` 的全部路径。预计 1–2 h。
- **契约**：右值元素被移动构造到插入点，其他语义与 V01/V02 一致；`MoveOnly` 容器可插入，不能意外要求拷贝构造。
- **注意点**：只在最终构造新元素时转发一次，别在分支间重复移动源对象；自引用右值插入要有明确测试，观察标准行为后再确定实现顺序。可复用 V01/V02 内部工具，但不能牺牲异常保证。
- **测试与预期**：头部、中部、尾部、容量内/扩容、MoveOnly、返回迭代器、生命周期和异常注入均通过；与 `std` 对照元素，与类型系统对照返回类型。
- **完成物**：右值重载及共用逻辑回归；提交建议 `feat(vector): add rvalue insert`。

## V04 任意位置 emplace

- **目标**：实现 `emplace(const_iterator, Args&&...)`。预计 2–3 h。
- **契约**：在指定位置原位构造元素，返回其迭代器；支持多参数、非拷贝和 MoveOnly 类型。
- **注意点**：扩容时参数可能引用旧元素，必须先构造新元素再迁移旧区间；不要先移动旧元素再使用 `args`。容量内插入要正确处理“构造临时元素”和“向后搬移”的异常边界。
- **测试与预期**：多参数构造、头部/中部/尾部、扩容、自引用参数、MoveOnly、构造异常和搬移异常；`emplace` 返回引用位置与 `std` 一致，存活计数归零。
- **完成物**：实现及异常矩阵；提交建议 `feat(vector): implement positional emplace`。

## V05 重复值 insert(pos, count, value)

- **目标**：一次插入多个相同元素。预计 1.5–2.5 h。
- **契约**：`count==0` 时不改变容器并返回 `pos`；否则在 `pos` 前形成 `count` 个 `value`，返回首个新元素迭代器。
- **注意点**：先检查 `size()+count` 的溢出和 `max_size`；扩容时按前缀、新区间、后缀分段回滚；容量内要防止重复构造覆盖旧后缀；保护 `value` 自引用。
- **测试与预期**：0、1、多个、头/中/尾、空容器、容量内/扩容、自引用、超大 count、构造异常；结果和返回位置与 `std` 对照，capacity 只验证本项目策略及标准下限。
- **完成物**：重复插入及计数测试；提交建议 `feat(vector): add counted insert`。

## V06 范围 insert(pos, first, last)

- **目标**：支持外部输入范围，不假设来源可随机访问。预计 2–3 h。
- **契约**：将 `[first,last)` 按原顺序插入 `pos` 前；空范围返回 `pos`，非空返回首个插入元素；支持 input iterator。
- **注意点**：若只能单遍读取，不能先 `distance` 再直接复用输入迭代器；可先暂存或采用符合输入迭代器语义的路径。标准不要求支持来源就是本容器的自范围插入，本任务不把未定义场景写成验收。
- **测试与预期**：`std::array`、指针、自定义单遍输入范围、空范围、头/中/尾、容量内/扩容、构造异常；元素顺序与 `std` 一致，输入范围只遍历预期次数。
- **完成物**：范围插入及输入迭代器测试；提交建议 `feat(vector): add range insert`。

## V07 initializer_list insert

- **目标**：实现 `insert(pos, std::initializer_list<T>)`。预计 0.5–1 h。
- **契约**：语义等价于以列表 `begin/end` 调用 V06，返回首个元素位置，空列表返回 `pos`。
- **注意点**：优先复用已验证的范围实现，不复制一套回滚逻辑；不要错误转发列表元素为右值。
- **测试与预期**：空列表、不同元素、头/中/尾、扩容和异常场景均与 `std` 对照；移动/拷贝计数符合列表为 const 元素的事实。
- **完成物**：轻量重载和回归；提交建议 `feat(vector): add initializer-list insert`。

## V08 erase(pos)

- **目标**：删除一个有效元素并返回后继位置。预计 1–1.5 h。
- **契约**：删除后 `size-1`，后续元素前移；删除末元素返回 `end()`，其余返回原位置对应的新元素；`capacity` 不变。
- **注意点**：从前向后移动赋值，最后只析构一个尾部对象；空容器和 `pos==end()` 是前置条件违反，不用专门“修复”为合法操作。
- **测试与预期**：首/中/尾、单元素、连续删除、MoveOnly、返回迭代器和容量均与 `std` 对照；析构次数恰好一次净减少，移动赋值异常时无泄漏。
- **完成物**：实现及生命周期测试；提交建议 `feat(vector): implement single-element erase`。

## V09 erase(first, last)

- **目标**：删除任意范围。预计 1–1.5 h。
- **契约**：空范围不改动并返回 `last` 对应位置；删除 `[first,last)` 后返回指向后继的迭代器；全删等价于 `clear()` 但不降低容量。
- **注意点**：先计算删除数量再搬移尾部，析构剩余旧尾部；避免对空指针做无意义指针运算。
- **测试与预期**：空范围、首/中/尾范围、全部、连续范围删除、MoveOnly、返回值和容量；与 `std` 对照，析构计数和存活计数正确。
- **完成物**：范围删除实现；提交建议 `feat(vector): implement range erase`。

## V10 assign 三族接口

- **目标**：实现 `assign(count,value)`、`assign(first,last)`、`assign(initializer_list)`。预计 2–3 h。
- **契约**：用新内容替换旧内容，旧元素全部析构，最终大小等于来源大小；范围版本支持 input iterator。
- **注意点**：明确复用容量与重新分配的边界；不能让旧元素存活到新内容已覆盖之后。发生异常时至少保证容器有效，并尽量提供 strong guarantee；自范围不在标准保证内，不列入测试。
- **测试与预期**：从大到小、从小到大、空来源、空目标、外部输入范围、初始化列表、扩容、构造/赋值异常；与 `std` 对照元素和容量不变式，生命周期对账。
- **完成物**：三种重载和测试；提交建议 `feat(vector): add assign overloads`。

## V11 反向迭代器接口

- **目标**：补齐 `rbegin/rend` 及 const、`crbegin/crend`。预计 1–1.5 h。
- **契约**：反向遍历顺序为末元素到首元素，空容器 `rbegin()==rend()`；返回类型由已有 `reverse_iterator` 构造。
- **注意点**：复用阶段三的 `reverse_iterator`，不要另写反向指针类；检查 const 转换和底层 `base()` 是否对应正向位置。
- **测试与预期**：非空/空、只读遍历、引用修改、`base()`、`crbegin/crend` 类型与 `noexcept` 同 `std` 对照；与 `distance/advance` 协作通过。
- **完成物**：接口与反向遍历测试；提交建议 `feat(vector): add reverse iterator accessors`。

## V12 shrink_to_fit 与容量语义

- **目标**：实现非绑定请求的 `shrink_to_fit()`。预计 1–1.5 h。
- **契约**：元素和顺序不变，容量可降为 `size`；空容器可释放全部存储；标准允许实现不处理请求，但本项目选择实际收缩。
- **注意点**：复用迁移和异常回滚，不要直接缩小指针数值；迁移失败时旧容器必须完整。不要断言 `std` 一定收缩或容量等于 size。
- **测试与预期**：空、size==capacity、size<capacity、MoveOnly、迁移异常；本项目容量目标达成，元素与 `std` 对照，旧资源无泄漏。
- **完成物**：收缩实现和容量测试；提交建议 `feat(vector): implement shrink_to_fit`。

## V13 get_allocator 与非成员 swap

- **目标**：补齐分配器访问和同类型容器交换入口。预计 0.5–1 h。
- **契约**：`get_allocator()` 返回当前 allocator 类型的副本；非成员 `swap(a,b)` 等价于 `a.swap(b)`，保持三根指针所有权交换。
- **注意点**：当前 vector 将 allocator 类型固定为项目 allocator，不在这项任务里临时扩展成完整双模板参数；后续若增加 allocator 模板参数需单独立项。
- **测试与预期**：返回类型和 `noexcept` 与接口设计一致；交换空/非空容器后元素与 `std` 对照，生命周期不变，ADL 调用可用。
- **完成物**：接口和交换测试；提交建议 `feat(vector): add allocator access and free swap`。

## V14 比较运算与 C++20 接口选择

- **目标**：实现容器内容比较，并明确 `<=>` 还是手写关系运算符的路线。预计 1.5–2 h。
- **契约**：相等比较要求同长且逐项相等；字典序比较与 `lexicographical_compare` 一致，不比较 capacity 或地址。
- **注意点**：C++20 优先研究 `operator<=>` 与 `std::compare_three_way` 的约束，不为不支持的元素硬造三路比较；若当前基础不足，先实现 `==` 和 `<` 并记录剩余接口。
- **测试与预期**：相同、不同长度、前缀、首/中/尾差异、空容器；布尔结果与 `std::vector` 对照，返回类型通过静态检查。
- **完成物**：比较实现和 A05 的前置需求；提交建议 `feat(vector): add content comparisons`。

## V15 vector 阶段毕业：随机差分与文档

- **目标**：证明所有接口能组合工作，而不是各自孤立通过。预计 2–4 h。
- **契约**：固定随机种子，混合执行 push/emplace/insert/erase/resize/reserve/assign/clear，逐步与 `std::vector<int>` 对照。
- **注意点**：只在标准允许时比较容量；记录每次操作，失败时打印种子和操作序列；为 ThrowingItem 保留确定性异常矩阵，不依赖随机异常测试代替它。
- **测试与预期**：至少 1,000 次确定性操作，元素、size、empty 始终一致；ASan/UBSan 无问题，存活计数归零，全量 `ctest` 绿；roadmap 将 vector 标为完成，形成扩容和异常安全笔记。
- **完成物**：随机回归、阶段文档和最终提交；提交建议 `test(vector): add randomized differential coverage`。

---

# 第二阶段：algobase（A01–A06）

> 本阶段可穿插在 vector 任务中，但最迟在 list 前完成。所有算法同时验证普通区间、空区间和迭代器类别；禁止直接调用 `std` 算法充当实现。

## A01 copy 与 copy_n

- **目标**：实现前向复制。预计 1–1.5 h。
- **契约**：`copy(first,last,out)` 返回输出终点；`copy_n(first,n,out)` 从首元素复制 n 个，n<=0 不产生写入。
- **注意点**：适合源在目标左侧的正向复制，重叠且目标在右侧时不能用正向 copy 冒充 `copy_backward`。
- **测试与预期**：空范围、不同数组、vector/list 迭代器、n=0/1/全范围；结果及返回位置与 `std` 对照，MoveOnly 不被无意要求。
- **完成物**：`algo.hpp` 实现和 `test_algo` 用例；提交建议 `feat(algo): add copy algorithms`。

## A02 copy_backward

- **目标**：实现从区间尾部向前的复制。预计 1 h。
- **契约**：输入为双向区间，返回输出区间起点；结果保持元素原顺序。
- **注意点**：输出参数是目标终点而非起点；递减前必须保证不越过起点。
- **测试与预期**：空范围、独立区间、同数组右移重叠场景；与 `std::copy_backward` 对照，正向 copy 的错误反例能证明本实现必要。
- **完成物**：实现和重叠测试；提交建议 `feat(algo): add copy_backward`。

## A03 fill 与 fill_n

- **目标**：实现区间赋值。预计 0.75–1 h。
- **契约**：`fill` 对每项赋同一值；`fill_n` 返回写入后的输出位置，非正 count 不写。
- **注意点**：`value` 若引用区间内对象，按标准语义观察并记录，不擅自扩展保证。
- **测试与预期**：空/非空、部分区间、只读源值、计数返回位置；与 `std` 对照赋值结果和返回位置。
- **完成物**：实现和测试；提交建议 `feat(algo): add fill algorithms`。

## A04 min、max 与 minmax

- **目标**：实现支持自定义比较器的元素选择。预计 1–1.5 h。
- **契约**：返回 const 引用或 pair，默认使用 `<`；相等元素的位置与标准一致，`minmax` 中 max 返回最后一个等值最大元素。
- **注意点**：避免返回值引用悬空，initializer_list 版本若暂不支持应单列任务而非返回悬空引用。
- **测试与预期**：两值、相等、逆序比较器、自定义类型、返回引用别名；与 `std` 对照值和地址语义，比较次数不高于标准所需量级。
- **完成物**：实现和比较器测试；提交建议 `feat(algo): add min and max algorithms`。

## A05 lexicographical_compare

- **目标**：实现双范围字典序比较。预计 1–1.5 h。
- **契约**：找首个不相等元素并比较；若一方是另一方前缀，较短者较小；支持两套迭代器和自定义比较器。
- **注意点**：不能先比较 size 再遍历；比较器使用顺序要满足严格弱序，不能用 `<=` 替代 `<`。
- **测试与预期**：空/空、空/非空、前缀、首/中差异、不同长度、自定义降序；与 `std` 对照并服务 V14。
- **完成物**：实现和组合矩阵；提交建议 `feat(algo): add lexicographical compare`。

## A06 find、find_if、equal 与算法阶段验收

- **目标**：建立后续容器测试和查找所需算法。预计 1.5–2 h。
- **契约**：`find` 返回首个匹配位置，找不到返回 last；`find_if` 接受谓词；`equal` 判断对应元素相等并处理长度。
- **注意点**：单遍输入迭代器不得被重复遍历；双范围 `equal` 要明确使用 C++20 四迭代器形式还是双终点形式。
- **测试与预期**：首/中/尾命中、未命中、空范围、自定义谓词、不同长度、输入迭代器；与 `std` 对照返回位置和布尔值，全量 `ctest` 绿。
- **完成物**：实现、算法笔记和阶段提交；提交建议 `feat(algo): add fundamental search algorithms`。


---

# 第三阶段：list（L01–L16）

> 核心预期：理解“迭代器稳定”不等于“对象不需要析构”。list 的所有权在节点，哨兵不存储 T；比较 splice/merge 的源、目标位置时，不得照搬 std 的实现细节。

## L01 节点、哨兵与空容器骨架

- **目标**：建立 `list.hpp`、`test_list.cpp` 和空链表不变式。预计 1.5–2 h。
- **契约**：默认构造后 `empty()==true`、`size()==0`、`begin()==end()`；哨兵的 `next` 和 `prev` 都指向自身；析构不构造或析构任何 T。
- **注意点**：把节点基类（只有链接）与含值节点分开思考，避免为哨兵构造 T；size 可选择计数器，若选择遍历统计则接受其复杂度。
- **测试与预期**：空容器接口、默认析构、多个空对象互不影响；新增 CMake 目标可构建，全量测试保持绿色。
- **完成物**：节点和哨兵实现；提交建议 `feat(list): add sentinel-based list skeleton`。

## L02 双向迭代器与 const 转换

- **目标**：实现节点迭代器及 traits。预计 2–3 h。
- **契约**：`++/--` 沿 next/prev 移动，解引用得到 T 引用；`iterator` 可转 `const_iterator`，反向不被允许；`iterator_traits` 为 bidirectional。
- **注意点**：`end()` 是哨兵而不是 nullptr；`operator->` 返回元素地址；跨容器比较未定义，不作为功能。
- **测试与预期**：静态检查 value_type、reference、pointer、difference_type、category；正反向遍历与 `std::list` 对照，`advance/distance` 协作通过，const 只读正确。
- **完成物**：迭代器和类型测试；提交建议 `feat(list): implement bidirectional iterators`。

## L03 尾部插入与首尾访问

- **目标**：实现 `push_back`、`emplace_back`、`front/back`。预计 1–2 h。
- **契约**：新节点链接在哨兵之前，首元素同时满足 front/back 指向它；emplace 原位完美转发，返回元素引用。
- **注意点**：先完整构造并链接新节点再提交 size，分配或构造失败不得改变链表；`front/back` 空容器仍是前置条件违反。
- **测试与预期**：左值、右值、多参数、MoveOnly、空/非空、构造异常；元素和引用写入与 `std::list` 对照，迭代器指向稳定，存活计数对账。
- **完成物**：尾部修改器；提交建议 `feat(list): add back insertion and element access`。

## L04 头部插入

- **目标**：实现 `push_front`、`emplace_front`。预计 1–1.5 h。
- **契约**：节点链接在哨兵之后，原首节点及迭代器保持有效；返回和元素语义与 `std::list` 对齐。
- **注意点**：四个链接赋值顺序必须覆盖自洽，构造完成前不能暴露半链接节点。
- **测试与预期**：连续头插形成逆序，头尾混合插入、MoveOnly 和异常回滚；begin/front 正确，旧迭代器仍指向原元素。
- **完成物**：头部修改器；提交建议 `feat(list): add front insertion`。

## L05 pop、clear 与析构完整性

- **目标**：实现 `pop_front/pop_back/clear` 和节点递归释放的迭代形式。预计 1.5–2 h。
- **契约**：每次 pop 删除对应节点并析构一次 T；clear 后回到 L01 空不变式，capacity 概念不引入。
- **注意点**：先保存 next 再释放当前节点；析构函数遍历链表而不是递归，避免深递归；空容器 pop 不在测试范围。
- **测试与预期**：首/尾/单元素、连续 pop、clear 后复用、清空后析构、ThrowingItem 析构计数；与 `std` 对照元素，存活归零。
- **完成物**：删除与清理实现；提交建议 `feat(list): implement pop and clear`。

## L06 拷贝、移动、赋值与 swap

- **目标**：完成链表所有权规则。预计 2–3 h。
- **契约**：拷贝深复制节点；移动接管哨兵链接和 size；swap 后两条链表及迭代器语义正确，源链表可析构和复用。
- **注意点**：空链表移动时也要恢复源哨兵自环；非空移动需把首尾节点重新接到目标哨兵；拷贝失败销毁已复制前缀。
- **测试与预期**：空/非空、自赋值、自交换、移动后源使用、拷贝异常；与 `std` 对照元素，验证已有节点地址在 swap 后仍对应同一元素，生命周期无泄漏。
- **完成物**：特殊成员函数；提交建议 `feat(list): implement ownership operations`。

## L07 resize

- **目标**：实现缩容与扩容双重载。预计 1.5–2 h。
- **契约**：缩小时删除尾节点；扩大时追加默认或指定值元素；count 不变时无操作。
- **注意点**：扩容逐节点提交，构造异常时已新增节点是否保留要与所声明异常保证一致；优先提供 strong guarantee 时先构建临时链再 splice。
- **测试与预期**：0、缩小、扩大、相同大小、默认/填充、MoveOnly 默认构造、构造异常；与 `std` 对照内容，生命周期正确。
- **完成物**：resize 实现；提交建议 `feat(list): add resize overloads`。

## L08 任意位置 insert 与 emplace

- **目标**：在迭代器前插入单个值或原位构造。预计 1.5–2 h。
- **契约**：返回新节点迭代器；插入到 end 等价尾插，插入到 begin 等价头插；已有迭代器和引用不失效。
- **注意点**：新节点一次构造后链接到 `pos->prev` 与 `pos` 之间，不移动任何已有 T；emplace 参数转发一次。
- **测试与预期**：首/中/尾、MoveOnly、多参数、异常构造、旧迭代器地址保持；与 `std::list` 对照元素和返回位置。
- **完成物**：单元素修改器；提交建议 `feat(list): add positional insert and emplace`。

## L09 count、range、initializer_list insert

- **目标**：完成批量插入家族。预计 2–3 h。
- **契约**：count==0 或空范围返回 pos；非空返回首个新节点；输入范围顺序保持，支持单遍迭代器。
- **注意点**：可以逐个构造并链接，但异常保证必须明确；若承诺 strong guarantee，先构造临时链再一次性接入；不要重复读取输入范围。
- **测试与预期**：0/1/n、空范围、外部输入范围、初始化列表、首/中/尾、构造第 N 个失败；与 `std` 对照，旧节点稳定且无泄漏。
- **完成物**：批量插入及异常矩阵；提交建议 `feat(list): add bulk insert overloads`。

## L10 erase 单点与范围

- **目标**：删除节点并返回后继迭代器。预计 1–1.5 h。
- **契约**：删除 pos 后返回 next；范围删除返回 last；其他节点和迭代器不受影响，size 正确减少。
- **注意点**：先把返回值保存为迭代器再解链；范围含 end 作为 last 合法，first==last 无操作。
- **测试与预期**：首/中/尾、单元素、空范围、全范围、连续 erase、返回位置、旧迭代器稳定；与 `std` 对照并核对析构次数。
- **完成物**：删除接口；提交建议 `feat(list): implement erase overloads`。

## L11 assign 与完整构造家族

- **目标**：完成 count/range/initializer_list assign，并补范围构造和 initializer_list 构造。预计 2 h。
- **契约**：旧节点全部释放，新内容按来源顺序建立；支持外部 input iterator；空来源回到空不变式。
- **注意点**：优先用临时 list 构建再 swap 获得 strong guarantee；范围构造不复制 assign 逻辑，可共享私有节点范围构造工具。
- **测试与预期**：构造和 assign 的空/非空、不同长度、单遍来源、异常第 N 个、赋值后旧迭代器仅按标准判断失效；与 `std` 对照元素，存活归零。
- **完成物**：构造和替换接口；提交建议 `feat(list): complete construction and assign`。

## L12 remove 与 remove_if

- **目标**：按值或谓词删除所有匹配节点。预计 1–1.5 h。
- **契约**：返回被删除节点数（C++20 语义）；只删除匹配项，其他节点地址和相对顺序不变。
- **注意点**：遍历时先保存 next 再 erase；不能直接返回 void 的旧接口而漏掉类型对照。
- **测试与预期**：无匹配、首/尾/连续/全部匹配、自定义谓词、返回数量、旧迭代器稳定；与 `std::list` 对照。
- **完成物**：条件删除实现；提交建议 `feat(list): add remove algorithms`。

## L13 unique

- **目标**：删除相邻重复元素，支持自定义二元谓词。预计 1–1.5 h。
- **契约**：每组相邻等值元素只保留首个，返回删除数量；不会删除非相邻重复值。
- **注意点**：比较完成后再决定删除，不能因提前移动而丢失比较对象；保持被保留节点地址不变。
- **测试与预期**：空、单元素、全相同、无重复、交替重复、谓词版本和返回计数；与 `std::list` 对照。
- **完成物**：unique 实现；提交建议 `feat(list): add unique`。

## L14 splice 三种形式

- **目标**：实现整链、单节点、节点范围的常量时间转移。预计 2.5–4 h。
- **契约**：节点从源链表解链接入目标 pos 前，不构造/析构 T；源和目标 size 同步变化，转移节点迭代器仍有效。
- **注意点**：正确处理同一链表内 splice 及位置已在目标前等边界；范围形式计算 size 时不要重复遍历 input 以外的迭代器导致意外复杂度。
- **测试与预期**：整链、单点、空范围、部分/全部范围、同链/跨链、空源/空目标、size 和地址；与 `std` 对照内容，ASan 无断链或双释放。
- **完成物**：splice 和链表不变式测试；提交建议 `feat(list): implement splice`。

## L15 merge 与 sort

- **目标**：在有序链表上归并，并用归并排序实现稳定排序。预计 3–5 h。
- **契约**：merge 后两链有序且保持稳定性，源链变空；sort 支持默认 `<` 和自定义比较器，节点不重新分配，引用保持有效。
- **注意点**：不能调用 `std::sort`；比较器或节点操作异常时两链仍须可析构。可采用逐段归并或拆分递归，记录时间 O(n log n)、额外空间策略。
- **测试与预期**：空/单/已序/逆序/重复/随机序列、自定义降序、稳定性、节点地址和 size；与 `std::list` 对照排序结果，比较次数符合量级。
- **完成物**：merge、sort 和复杂度记录；提交建议 `feat(list): implement merge and stable sort`。

## L16 reverse、比较与 list 阶段毕业

- **目标**：完成链表接口并进行组合验证。预计 2–3 h。
- **契约**：reverse 只改链接，不构造/析构元素；比较按字典序；随机混合修改与 `std::list<int>` 对照。
- **注意点**：reverse 后哨兵链接和 size 不变；随机测试覆盖 splice 时单独维护 std 目标序列，失效规则只检查标准保证。
- **测试与预期**：reverse 空/单/多元素、比较矩阵、至少 1,000 次固定种子操作、ASan/UBSan、构造析构对账、全量测试绿；roadmap 勾选 list。
- **完成物**：随机差分和阶段笔记；提交建议 `test(list): complete differential list coverage`。

---

# 第四阶段：deque（D01–D12）

> 核心预期：deque 是“块数组 + 中控块指针数组”，不是 vector 和 list 的拼接。先画清 `node/first/last/current`，再写代码。每个涉及两个块的操作都要附一张图或断言说明。

## D01 块布局、中控结构与空 deque

- **目标**：建立 `deque.hpp`、块大小策略和空容器表示。预计 2–3 h。
- **契约**：默认构造不构造 T；`empty/size` 正确，`begin()==end()`；析构释放中控和块资源。
- **注意点**：块大小可编译期常量，不能假设所有 T 都同成本；明确首尾迭代器共享同一个 node 还是各持有 node；空容器避免 nullptr 指针算术。
- **测试与预期**：创建/销毁空对象、多个空对象、size 为 0；新增 `test_deque` 目标，全量构建通过。
- **完成物**：结构骨架和布局图；提交建议 `feat(deque): add segmented storage skeleton`。

## D02 跨块随机访问迭代器

- **目标**：实现 deque 迭代器的全随机访问语义。预计 3–5 h。
- **契约**：`++/--/+/-/+=/-=/[]` 能跨块；同容器 `it2-it1` 等于元素距离；比较和 traits 符合 random_access。
- **注意点**：处理负下标和块内负数除法，不能直接依赖 C++ 向零截断得到错误块号；`current==last` 时递增要切到下一块 first。
- **测试与预期**：块内、跨一块、跨多块、负位移、正负距离、空/单元素；与 `std::deque` 下标和遍历结果对照，`advance/distance` 通过。
- **完成物**：迭代器及边界测试；提交建议 `feat(deque): implement segmented random-access iterators`。

## D03 构造、访问与首个块生命周期

- **目标**：实现默认/填充/范围构造以及 `operator[]/at/front/back`。预计 2–3 h。
- **契约**：构造后元素按顺序分布在块中；at 越界抛 `out_of_range`；范围构造支持 input iterator。
- **注意点**：首块建立后所有指针和中控槽位必须形成不变式；构造第 N 个失败时只析构已构造元素并释放已分配块。
- **测试与预期**：0、1、不足一块、恰好一块、跨块、const 访问、越界和异常回滚；与 `std::deque` 对照，存活计数归零。
- **完成物**：构造和访问接口；提交建议 `feat(deque): add construction and element access`。

## D04 push_back 与 emplace_back

- **目标**：实现尾部追加及跨块扩展。预计 2–3 h。
- **契约**：尾部有空位时原位构造，否则分配新块并更新尾迭代器；返回引用，旧元素内容不变。
- **注意点**：先分配新块再构造元素，失败时释放新块；中控容量不足可暂用 D07 的预留接口，不能泄漏旧中控。
- **测试与预期**：块尾边界、连续跨多块、MoveOnly、多参数、分配/构造异常；与 `std::deque` 对照元素和 size，生命周期对账。
- **完成物**：尾部增长；提交建议 `feat(deque): add back insertion`。

## D05 push_front 与 emplace_front

- **目标**：实现头部追加及向前扩块。预计 2–3 h。
- **契约**：头部有空位时在前一位置构造，否则在前面分配新块；front 始终为新元素。
- **注意点**：首迭代器的 `current==first` 时不能简单 `--current`；新块尾位置计算必须依赖块大小，不能假设当前块已满。
- **测试与预期**：空容器、块首边界、头尾交替增长、MoveOnly、异常；与 `std::deque` 对照顺序和引用，所有块可释放。
- **完成物**：头部增长；提交建议 `feat(deque): add front insertion`。

## D06 pop_front、pop_back 与 clear

- **目标**：删除首尾元素并回收不再需要的块。预计 2 h。
- **契约**：size 减一，front/back 更新；clear 后为空且可继续头尾插入。
- **注意点**：析构元素和释放块是两件事；删到块边界时及时更新 node，保留一个基础块的策略可以不同但不能失去空不变式。
- **测试与预期**：单元素、块边界、连续清空、clear 后复用、头尾交替删除；与 `std` 对照，构造析构和分配释放对账。
- **完成物**：删除和清理；提交建议 `feat(deque): implement pop and clear`。

## D07 中控扩容与异常安全

- **目标**：实现 map/node 指针数组的独立增长。预计 2.5–4 h。
- **契约**：中控槽不足时迁移节点指针而不迁移 T，块地址保持不变；新旧中控最终释放正确。
- **注意点**：指针迁移可以 noexcept 化，先分配新中控再提交；若节点居中策略需要平移，更新首尾 node 指针但不动 current/first/last 所指元素。
- **测试与预期**：连续头尾增长触发多次中控扩容、节点地址稳定、分配异常原容器不变、clear 后资源对账；ASan/UBSan 通过。
- **完成物**：中控管理和异常测试；提交建议 `feat(deque): implement map growth`。

## D08 拷贝、移动、赋值与 swap

- **目标**：完成 deque 所有权规则。预计 2.5–4 h。
- **契约**：拷贝逐元素深复制；移动接管中控和首尾迭代器；swap 交换资源，源和目标都可安全析构。
- **注意点**：移动迭代器含有 node 指针，必须连同中控所有权一起考虑；空源恢复为合法空状态，不能保留指向目标中控的悬空 node。
- **测试与预期**：空/单块/多块、自赋值、自交换、移动后复用、拷贝异常；与 `std::deque` 对照元素，生命周期与地址稳定性符合标准。
- **完成物**：特殊成员函数；提交建议 `feat(deque): implement ownership operations`。

## D09 中部 insert 与 emplace

- **目标**：完成单点、count、range、initializer_list 插入。预计 4–6 h。
- **契约**：在 pos 前插入，返回首个新元素；支持 MoveOnly 和 input range；中间元素顺序与 `std::deque` 一致。
- **注意点**：根据靠近头或尾选择搬移方向；先实现单点再推广批量，分别处理块内空位和新增块。迭代器失效只按标准文档，不把 std 的具体失效巧合当契约。
- **测试与预期**：首/中/尾、块边界、0/1/n、空范围、扩容、构造/移动异常、自引用单值；结果与 `std` 对照，所有对象可析构。
- **完成物**：批量修改器和异常矩阵；提交建议 `feat(deque): add positional insertion`。

## D10 erase 单点与范围

- **目标**：实现删除并压缩元素区间。预计 2.5–4 h。
- **契约**：返回后继位置，size 正确减少，空范围无操作，全删回到空；必要时释放空块。
- **注意点**：选择较短搬移侧，处理跨块移动赋值；删除后首尾迭代器必须重新形成一致状态。
- **测试与预期**：首/中/尾、跨块范围、全部、空范围、单元素、连续删除、MoveOnly；与 `std` 对照返回位置和内容，生命周期正确。
- **完成物**：删除接口；提交建议 `feat(deque): implement erase overloads`。

## D11 resize 与 assign

- **目标**：完成大小调整和替换接口。预计 2–3 h。
- **契约**：resize 支持默认/填充，assign 支持 count/range/list；构造和修改失败时满足已声明异常保证。
- **注意点**：优先复用 pop/push 和已验证范围工具，但不能在范围 assign 中丢失单遍输入；空目标和跨块目标都要覆盖。
- **测试与预期**：缩到 0、缩一块、扩多块、同大小、外部输入范围、初始化列表、异常回滚；与 `std::deque` 对照，存活计数对账。
- **完成物**：接口与测试；提交建议 `feat(deque): add resize and assign`。

## D12 deque 阶段毕业：随机差分与边界审计

- **目标**：验证 deque 的组合不变式。预计 3–5 h。
- **契约**：固定随机种子执行头尾插入删除、中部 insert/erase、resize、assign 和遍历，与 `std::deque<int>` 对照。
- **注意点**：专门让 size 在块边界两侧反复穿越；记录每次操作和随机种子；额外用计数类型审计构造/析构，不比较 std 的块数。
- **测试与预期**：至少 2,000 次操作、正向/反向/随机下标一致，ASan/UBSan 无错误，全量测试绿；形成“迭代器四个指针”知识笔记并勾选 roadmap。
- **完成物**：随机测试和阶段文档；提交建议 `test(deque): complete segmented storage coverage`。

---

# 第五阶段：容器适配器与堆（Q01–Q08）

## Q01 stack 适配器

- **目标**：基于 deque 实现 stack，并允许指定底层容器。预计 1–1.5 h。
- **契约**：默认 `deque<T>`，提供 `empty/size/top/push/emplace/pop`；push 委托 back 操作，top 委托 back。
- **注意点**：底层容器通常作为 protected 成员 `c`；模板约束不能用不支持 back 的容器却给出难以理解错误。
- **测试与预期**：LIFO 顺序、MoveOnly、多参数、默认和指定 vector/list 底层、异常传播、接口类型；与 `std::stack` 对照，全量测试绿。
- **完成物**：`stack.hpp` 和适配器测试目标；提交建议 `feat(adapter): implement stack`。

## Q02 queue 适配器

- **目标**：实现 FIFO 队列。预计 1–1.5 h。
- **契约**：push/emplace 走 back，pop 走 front，front/back 提供双 const 访问；底层容器语义不被改变。
- **注意点**：vector 没有 pop_front，不能作为合法 queue 默认底层；通过 concept 或实例化错误验证约束。
- **测试与预期**：FIFO、头尾访问、MoveOnly、deque/list 底层、空/单元素和异常；与 `std::queue` 对照。
- **完成物**：`queue.hpp` 和测试；提交建议 `feat(adapter): implement queue`。

## Q03 push_heap

- **目标**：在随机访问区间实现上滤。预计 1.5–2 h。
- **契约**：`[first,last-1)` 已是堆，加入末元素后全区间仍为堆；支持自定义比较器。
- **注意点**：先保存待上滤元素再移动父节点，父下标避免 `(hole-1)/2` 在 hole=0 时回绕。
- **测试与预期**：空/单元素、根上滤、多层上滤、重复值、自定义最小堆；用堆性质断言并与 `std::push_heap` 对照结果或等价堆。
- **完成物**：`heap_algo.hpp` 和测试；提交建议 `feat(heap): implement push_heap`。

## Q04 pop_heap

- **目标**：将堆顶移到区间末尾并恢复剩余堆。预计 2–3 h。
- **契约**：调用后最大值位于 `last-1`，`[first,last-1)` 为堆；支持比较器。
- **注意点**：下滤时先保存原末元素，选择子节点要符合比较器；不要用 swap 一路交换而丢失清晰的移动计数语义。
- **测试与预期**：单元素、两个元素、左右子选择、重复值、多层下滤、最小堆；堆性质与 `std::pop_heap` 对照。
- **完成物**：实现和下滤测试；提交建议 `feat(heap): implement pop_heap`。

## Q05 make_heap

- **目标**：从无序区间线性建堆。预计 1.5–2 h。
- **契约**：任意随机访问范围变为堆，支持自定义比较器，复杂度 O(n)。
- **注意点**：从最后一个非叶节点向前下滤；不要对每个元素都 push_heap 后仍声称 O(n)。
- **测试与预期**：空/单、已堆、逆序、随机、重复值、自定义比较；验证父节点性质，比较/移动计数用于说明量级。
- **完成物**：实现和性质测试；提交建议 `feat(heap): implement make_heap`。

## Q06 sort_heap

- **目标**：将堆排序为升序区间。预计 1.5–2 h。
- **契约**：反复 pop_heap 缩小堆，最终区间按比较器顺序排列；不要求稳定性。
- **注意点**：输入必须是同比较器的堆；排序后不再是原堆结构，不能混淆两种后置条件。
- **测试与预期**：空/单、重复、随机、升序/降序比较器；与 `std::sort_heap` 最终序列一致，并覆盖 priority_queue 前置场景。
- **完成物**：排序实现；提交建议 `feat(heap): implement sort_heap`。

## Q07 priority_queue

- **目标**：基于 vector 和堆算法实现优先级队列。预计 2–3 h。
- **契约**：默认最大堆，top 为堆顶，push/emplace 后 push_heap，pop 前 pop_heap 再 pop_back；支持自定义底层容器和比较器。
- **注意点**：比较器与容器要一起构造/移动；top 返回 const_reference，不能让用户修改堆顶破坏性质。
- **测试与预期**：默认大顶、自定义小顶、范围构造、MoveOnly、比较器状态、连续 push/pop；与 `std::priority_queue` 对照弹出顺序。
- **完成物**：适配器和堆集成；提交建议 `feat(adapter): implement priority_queue`。

## Q08 适配器与堆阶段验收

- **目标**：做组合随机验证和文档收尾。预计 1–2 h。
- **契约**：随机序列上逐次比较 priority_queue 与 `std::priority_queue` 的 top/pop；stack/queue 混合操作与 std 一致。
- **注意点**：heap 中间数组布局可与 std 不同，只验证堆性质和最终排序，不强行逐元素比较内部堆布局。
- **测试与预期**：至少 1,000 次操作、默认和自定义比较器、MoveOnly、全量 `ctest` 与 sanitizers 绿；roadmap 勾选适配器和 heap_algo。
- **完成物**：随机测试和阶段笔记；提交建议 `test(heap): add adapter and heap differential coverage`。


---

# 第六阶段：hashtable 与 unordered 容器（H01–H12）

> 核心预期：哈希表只保证平均复杂度，不保证遍历顺序。任何“我的桶顺序等于 std”的测试都是错误裁判；应比较键值内容、查找语义、引用稳定性和复杂度计数。

## H01 functional：hash 与 equal_to

- **目标**：建立常用键的哈希函数对象和相等判断。预计 1.5–2 h。
- **契约**：相同键在程序运行期间产生相同哈希；不同键尽量分散；`equal_to(a,b)` 与键相等语义一致。
- **注意点**：标准不规定具体哈希数值，不能用 `std::hash` 的数值相同作为验收；整数、指针、枚举和字符串分别设计，浮点特殊值如需要另行记录。
- **测试与预期**：重复调用确定、相等键同哈希、常见样本分布无明显聚集、相等判断正确；用固定输入复现分布，不依赖随机设备。
- **完成物**：`functional.hpp` 和测试；提交建议 `feat(functional): add basic hash objects`。

## H02 开链节点、桶数组与空表

- **目标**：建立 hashtable 的节点所有权和空表不变式。预计 2–3 h。
- **契约**：桶数组保存节点链入口，节点含值/hash/next；默认表 empty/size 正确，析构释放全部节点和桶。
- **注意点**：决定是否在节点缓存 hash，后续 rehash 和异常安全都受此影响；空桶用 nullptr，哨兵策略要与全局迭代器设计一致。
- **测试与预期**：空表创建销毁、指定初始桶数、0 桶请求归一化、多个空表互不影响；新增 `test_hashtable` 目标，全量构建绿。
- **完成物**：`hashtable.hpp` 骨架；提交建议 `feat(hashtable): add bucket and node storage`。

## H03 全局与桶内迭代器

- **目标**：实现 forward iterator 和 local_iterator。预计 2–3 h。
- **契约**：全局迭代器能跳过空桶遍历全部节点；local_iterator 只遍历一个桶；const 版本只读，traits 为 forward。
- **注意点**：`end()` 的表示必须统一；跨桶递增在当前节点 next 为 nullptr 时寻找下一个非空桶，不能进入野指针。
- **测试与预期**：空表、单桶多节点、多桶空桶间隔、const 遍历、traits 和 `distance`；与 unordered 容器排序后的内容对照，不比较顺序。
- **完成物**：迭代器和遍历测试；提交建议 `feat(hashtable): implement bucket iterators`。

## H04 唯一键 insert 与基础 rehash

- **目标**：实现不重复键的节点插入和必要扩容。预计 3–4 h。
- **契约**：新键插入返回 `(iterator,true)`，重复键返回 `(已有位置,false)` 且不修改；超过负载阈值时 rehash 后所有键仍可查找。
- **注意点**：先计算 hash 并查找重复，再分配节点；rehash 是重新链接还是重新分配节点必须明确，优先复用节点以保持引用稳定；新旧桶提交前完成必要分配。
- **测试与预期**：空表、碰撞链、重复插入、跨多次 rehash、MoveOnly、节点地址和引用稳定、分配异常无泄漏；与 `std::unordered_set` 对照查找结果而非顺序。
- **完成物**：插入和扩容实现；提交建议 `feat(hashtable): add unique insert and rehash`。

## H05 find、count 与 contains

- **目标**：实现键查找及等价键语义。预计 1–1.5 h。
- **契约**：找到返回节点迭代器，找不到返回 end；count 对唯一键表只能为 0/1；contains 返回布尔值。
- **注意点**：hash 相同不代表键相等，必须再调用 key_equal；支持自定义哈希和相等函数时，两者必须配套。
- **测试与预期**：空表、首/中/尾碰撞链、未命中、自定义相等、rehash 后查找；与 `std::unordered_set` 对照，结果不受桶顺序影响。
- **完成物**：查询接口；提交建议 `feat(hashtable): add key lookup`。

## H06 erase 与 clear

- **目标**：实现按键、按迭代器和范围删除。预计 2–3 h。
- **契约**：按值返回删除数量；按位置返回后继；范围删除返回 last；clear 释放全部值节点但保留可复用桶结构。
- **注意点**：碰撞链可能删除头节点，要更新桶入口；按迭代器删除前保存全局 next；范围删除要避免 next 已释放。
- **测试与预期**：链头/链中/链尾、唯一/全部、空范围、重复 erase 未命中、clear 后复用；与 `std` 对照返回数量和内容，析构对账。
- **完成物**：删除和清理实现；提交建议 `feat(hashtable): implement erase and clear`。

## H07 load_factor、reserve 与显式 rehash

- **目标**：完成负载因子控制接口。预计 2–3 h。
- **契约**：`load_factor=size/bucket_count`，`max_load_factor` 可读写；`rehash(n)` 满足桶数下限，`reserve(n)` 根据当前 max_load_factor 预留。
- **注意点**：除零处理、向上取整和 size 溢出要明确；不要求桶数为质数或等于 std；降低桶数也要保证键全部重新定位。
- **测试与预期**：空表、不同负载阈值、扩容/缩容/相同桶数、reserve 后插入少于预期次数不触发额外 rehash；与标准下限对照，不比较具体桶数。
- **完成物**：容量策略和计数测试；提交建议 `feat(hashtable): add load-factor controls`。

## H08 拷贝、移动、赋值与 swap

- **目标**：完成哈希表所有权和函数对象状态管理。预计 2.5–4 h。
- **契约**：拷贝深复制节点且保持键值；移动接管桶和节点；hash/equal/max_load_factor 的状态随语义正确转移；swap 后两表完整。
- **注意点**：不要只复制桶指针导致双释放；拷贝失败清理已复制节点；自定义有状态 hash 不能只复制节点而丢失函数状态。
- **测试与预期**：空/非空、碰撞、不同负载、函数对象状态、自赋值、自交换、移动后复用、拷贝异常；与 `std` 对照内容，存活归零。
- **完成物**：特殊成员函数；提交建议 `feat(hashtable): implement ownership operations`。

## H09 哈希异常与确定性随机差分

- **目标**：证明碰撞、扩容和异常下结构始终完整。预计 2.5–4 h。
- **契约**：固定种子混合 insert/erase/rehash/find，与 `std::unordered_set<int>` 对照集合内容；注入 hash 和元素构造异常。
- **注意点**：hash 抛异常不能造成桶链断裂；为恒等哈希或低质量哈希增加极端碰撞场景；随机测试不能代替针对性回滚测试。
- **测试与预期**：至少 2,000 次操作、全部键可查找、size 一致、ASan/UBSan 无错误、异常后存活计数正确；形成哈希异常保证说明。
- **完成物**：随机与异常测试；提交建议 `test(hashtable): add collision and exception coverage`。

## H10 unordered_set 外壳

- **目标**：将通用 hashtable 包装为符合习惯的集合接口。预计 2–3 h。
- **契约**：提供构造、insert/emplace、erase、find/count/contains、clear、容量和负载接口；键不可通过迭代器直接修改。
- **注意点**：不要复制底层逻辑；value_type 与 key_type 相同，迭代器解引用应为 const key 语义；比较内容时使用无序断言。
- **测试与预期**：默认/范围/列表构造、重复插入、MoveOnly、emplace、删除和 rehash；与 `std::unordered_set` 对照内容和接口返回类型。
- **完成物**：`unordered_set.hpp` 和公开 API 测试；提交建议 `feat(unordered): implement unordered_set`。

## H11 unordered_map 与键值修改器

- **目标**：实现 map 外壳及 `operator[]/at/try_emplace/insert_or_assign`。预计 3–5 h。
- **契约**：存储 `pair<const Key,T>`；`operator[]` 对不存在键默认构造 mapped value，不覆盖已有值；at 未命中抛 `out_of_range`；try_emplace 已存在时不移动参数；insert_or_assign 已存在时执行赋值。
- **注意点**：节点值构造和 pair const key 的赋值限制要与容器设计一致；不能通过先默认插入再覆盖来伪造 try_emplace 的“未发生构造”语义。
- **测试与预期**：存在/不存在键、默认值、at 越界、MoveOnly mapped、参数移动次数、重复插入和异常；与 `std::unordered_map` 对照键值与返回值。
- **完成物**：`unordered_map.hpp` 和修改器；提交建议 `feat(unordered): implement unordered_map modifiers`。

## H12 桶接口与 unordered 阶段毕业

- **目标**：补齐 bucket 观察接口，并完成两容器组合回归。预计 2–3 h。
- **契约**：`bucket_count/bucket_size/bucket(key)` 与当前结构一致；`begin(n)/end(n)` 只遍历指定桶；全表接口可组合使用。
- **注意点**：n 越界是前置条件违反；bucket_size 线性统计；公开 map/set 的哈希和相等函数访问器状态正确。
- **测试与预期**：空桶、碰撞桶、rehash 前后、local/global 遍历并集恰好覆盖全部节点；map/set 各至少 1,000 次固定种子操作，ASan/UBSan 和全量测试绿，勾选 roadmap。
- **完成物**：桶接口、随机回归和阶段笔记；提交建议 `test(unordered): complete bucket and container coverage`。

---

# 第七阶段：红黑树及 set/map 验证（R01–R20）

> 核心预期：红黑树最难的不是旋转，而是旋转/变色之后仍同时满足五条不变式。任何阶段都不拿树的形状与 `std::set` 比较；std 只负责键值、顺序和操作语义裁判，红黑性质由独立验证器负责。

## R01 独立红黑性质验证器与测试夹具

- **目标**：先建立能证明树是否正确的测试工具。预计 2–3 h。
- **契约**：验证器检查 BST 顺序、根黑、红节点子节点均黑、每条到空叶路径黑高一致、parent 链接、节点总数和 header 首尾关系。
- **注意点**：空叶视为黑色；空树黑高定义要统一；验证器只能读取结构，不得修复树。可通过测试专用 tree_access 暴露内部，避免污染 map/set 公共 API。
- **测试与预期**：手工构造合法空树、单黑根、合法旋转样例应通过；故意构造红根、红红冲突、黑高不等、parent 错误、顺序错误必须分别失败。
- **完成物**：`test_tree.cpp`、验证器和负例；提交建议 `test(tree): add red-black invariant validator`。

## R02 节点、颜色与 header 空树

- **目标**：建立 `rb_tree.hpp` 的节点所有权和空树表示。预计 2–3 h。
- **契约**：节点含 parent/left/right/color/value；header 不构造 T，空树 root 为空，leftmost/rightmost 均指向 header，size 为 0。
- **注意点**：header 的 parent/left/right 各自含义要写清楚，不能沿用普通节点直觉；析构采用迭代释放，避免深树递归过深。
- **测试与预期**：空树 begin==end、size/empty、多个空树互不影响、析构不构造 T；R01 对空树验证通过，新增 CMake 目标可构建。
- **完成物**：节点和 header 骨架；提交建议 `feat(tree): add node and header storage`。

## R03 双向树迭代器

- **目标**：实现中序 successor/predecessor。预计 2.5–4 h。
- **契约**：`++` 前往中序后继，`--` 前往中序前驱；`--end()` 在 nonempty 时得到最大键；traits 为 bidirectional，const 转换正确。
- **注意点**：有右子树时后继是右子树最左，否则向祖先找第一个左拐；header 参与边界但不能解引用；decrement begin 属前置条件违反。
- **测试与预期**：只有左/右链、左右混合、单节点、跨根、首末、空树和 const；中序结果与 `std::set` 对照，R01 在遍历后仍通过。
- **完成物**：迭代器和边界测试；提交建议 `feat(tree): implement inorder iterators`。

## R04 左旋、右旋与局部指针提交

- **目标**：实现并保持 parent/根/header 正确的旋转原语。预计 3–4 h。
- **契约**：旋转保持中序序列不变，局部根位置互换，祖父/孩子/parent 链接全部更新；旋转根节点时 header.parent 同步。
- **注意点**：先保存子树指针，按“接管中间子树 → 接回旧根 → 更新祖父和根”的顺序；只改颜色不能替代旋转，测试后必须恢复预期颜色再验证。
- **测试与预期**：左/右旋各自有/无中间子树、局部根/整树根、镜像样例；中序不变、parent 双向一致、R01 通过；不在本任务实现不完整公共 insert。
- **完成物**：旋转原语和结构测试；提交建议 `feat(tree): implement tree rotations`。

## R05 查找、lower_bound 与 upper_bound

- **目标**：在未开放插入前，用测试建树工具验证查找逻辑。预计 2 h。
- **契约**：find 返回等值节点或 end；lower_bound 是首个不小于键的位置，upper_bound 是首个大于键的位置，均在 O(log n) 路径上。
- **注意点**：测试树必须来自受控节点构建而非未完成的公共 insert；等值重复节点的边界语义可为后续 multiset 预留，但主线的唯一键必须明确。
- **测试与预期**：空树、命中/未命中、等于首末、介于两键、小于全部、大于全部、const 版本；与 `std::set` 对照返回键。
- **完成物**：查找实现；提交建议 `feat(tree): add ordered lookup`。

## R06 插入定位、根插入与叔叔为红的变色

- **目标**：建立唯一键节点插入和第一类 rebalancing。预计 3–4 h。
- **契约**：按 BST 找到父节点；重复键不创建节点并返回已有位置；新节点默认红色；叔叔为红时父叔变黑、祖父变红并向上继续。
- **注意点**：根最终必须为黑；parent/叔叔可能为空或 header 时不能当普通红节点读取；重复键应先于节点分配，构造失败不修改树。
- **测试与预期**：空树、左/右孩子、重复键、祖父左右两侧的叔叔红案例、连续向上变色；每次操作后 R01 和 size 正确。复杂旋转案例暂由 R07 接管，不在公共 API 留下“未知分支直接返回”。
- **完成物**：插入基础与变色；提交建议 `feat(tree): add insert recoloring`。

## R07 插入旋转：LL、RR、LR、RL 全矩阵

- **目标**：完成插入 fixup 的所有旋转分支。预计 4–6 h。
- **契约**：父红且叔非红时，按祖父左右及当前节点左右执行单旋转或双旋转，随后恢复根黑和黑高。
- **注意点**：旋转后要更新继续向上检查的节点；镜像分支不能只复制名称不换方向；header 不作为普通叔节点参与颜色判断。
- **测试与预期**：LL/RR/LR/RL 四个最小反例、祖父左右镜像、根旋转、多层插入序列 `[30,20,10]`、`[10,20,30]`、`[30,10,20]`、`[10,30,20]`；每个中间树都过 R01。
- **完成物**：完整插入 fixup；提交建议 `feat(tree): complete insert rebalancing`。

## R08 公共 insert/emplace 与最值维护

- **目标**：将完整插入接入公共 API，并维护 header 最左/最右。预计 2–3 h。
- **契约**：唯一键 insert 返回 pair；emplace 完美转发；插入新最小/最大值后 begin 和 `--end()` 更新，重复插入不改变任何结构。
- **注意点**：新节点构造、定位、链接、fixup、size 提交的顺序要支持异常回滚；最值更新只发生在真正插入后。
- **测试与预期**：升序/降序/随机/重复插入、MoveOnly、多参数、最值迭代器、构造异常；与 `std::set` 对照有序内容和返回值，R01 每步通过。
- **完成物**：公共插入接口；提交建议 `feat(tree): expose unique insert and emplace`。

## R09 删除辅助：transplant、后继与简单删除

- **目标**：先实现不破坏结构的删除工具，暂不公开不完整 erase。预计 3–4 h。
- **契约**：transplant 用子树替换另一子树并更新 parent；删除红叶子、黑叶子、只有单红子节点和双孩子时能找到中序后继。
- **注意点**：空节点也需要记录 parent 才能执行后续 fixup；双孩子删除要区分“后继就是右孩子”和“后继在更深处”；值节点所有权不能靠交换 pair<const Key,T> 赋值解决。
- **测试与预期**：每种辅助结构的最小树和镜像树、根/非根、空 child 的 parent 记录；R01 在允许不变色的简单案例通过，复杂双黑案例只验证辅助结果，不宣称 erase 已完成。
- **完成物**：内部删除工具和测试；提交建议 `feat(tree): add erase structure helpers`。

## R10 删除 fixup：兄弟为红及双黑向上传播

- **目标**：实现兄弟红色转换，以及兄弟和其孩子均为黑时的传播。预计 3–5 h。
- **契约**：兄弟红时先变色并绕 parent 旋转，把问题转成兄弟黑；兄弟黑且两个侄子均黑时兄弟变红，将额外黑色向 parent 上移；若 parent 原红则终止。
- **注意点**：x 可能为空，不能解引用；while 条件不能只靠 x!=root 而漏掉 x 的红色终止条件；旋转后 parent 关系必须以当前指针重新读取。
- **测试与预期**：x 位于左右两侧、兄弟位于左右两侧、根附近、连续向上传播、空 x；构造最小结构并用 R01 验证最终树，检查无死循环。
- **完成物**：传播和兄弟红分支；提交建议 `feat(tree): add erase recoloring cases`。

## R11 删除 fixup：远侄子为红的终止分支

- **目标**：实现通过一次旋转消除额外黑色的主终止案例。预计 3–5 h。
- **契约**：兄弟黑且远侄子红时，兄弟继承 parent 颜色，parent 和远侄子变黑，绕 parent 旋转，x 置为 root 后结束。
- **注意点**：“远”相对 x 的方向定义必须固定；空侄子视为黑色，不能调用其颜色成员而不做空值语义保护。
- **测试与预期**：左 x 的远侄在右、右 x 的远侄在左、兄弟孩子为空值组合、parent 为红/黑、局部和根旋转；最终红黑性质和 BST 内容均正确。
- **完成物**：远侄子终止分支；提交建议 `feat(tree): handle outer-nephew erase case`。

## R12 删除 fixup：近侄子红与全案例汇合

- **目标**：实现先旋转兄弟再转远侄子案例，并汇合完整 fixup。预计 3–5 h。
- **契约**：兄弟黑、近侄红且远侄黑时，近侄变黑、兄弟变红并旋转兄弟，然后进入 R11；所有删除路径最终恢复五条不变式。
- **注意点**：兄弟旋转只改变局部，不改变 parent 主体；镜像实现必须交换 left/right 而不是只交换颜色；完成前仍不公开残缺 erase。
- **测试与预期**：近红远黑、左右镜像、转换后远侄终止、与 R10/R11 的组合序列；对全部已列案例运行 R01，路径不重复释放节点。
- **完成物**：完整删除 fixup；提交建议 `feat(tree): complete erase rebalancing`。

## R13 公共 erase、最值更新与删除随机回归

- **目标**：开放单点、按键和范围删除，并验证删除后的迭代器。预计 3–5 h。
- **契约**：按位置返回后继，按键返回 0/1，范围返回 last；仅被删除节点迭代器失效；根、最左、最右、size 和 header 正确更新。
- **注意点**：先保存后继再删除；双孩子删除不能让用户看到重复键；释放节点时机要晚于所有必要颜色/parent 信息读取。
- **测试与预期**：叶子、单子、双子、根、连续删除同一棵树至空、删除后重新插入、随机 insert/erase 与 `std::set<int>` 对照；每步 R01，至少 2,000 次操作和 ASan/UBSan 通过。
- **完成物**：公共 erase 和随机差分；提交建议 `feat(tree): expose erase with full rebalancing`。

## R14 clear、拷贝、移动、赋值与 swap

- **目标**：完成红黑树所有权规则。预计 3–4 h。
- **契约**：clear 释放所有值节点并恢复空树；拷贝保持键集合且深复制；移动接管 root/header/size；swap 交换完整结构。
- **注意点**：拷贝可保持颜色结构或重新插入，但不能共享节点；移动后源 header 必须自洽；swap 后两个 header 的 parent/leftmost/rightmost 指针要重新对应。
- **测试与预期**：空/单节点/大树、自赋值、自交换、移动后复用、拷贝构造第 N 个失败；与 `std::set` 对照内容，R01 和存活计数通过。
- **完成物**：特殊成员函数；提交建议 `feat(tree): implement ownership operations`。

## R15 count、contains、equal_range 与完整查询

- **目标**：完成唯一键查询家族。预计 1.5–2 h。
- **契约**：count 为 0/1，contains 为布尔值，equal_range 返回 `[lower_bound,upper_bound)`；const/非 const 重载正确。
- **注意点**：优先复用 R05，不另写容易分叉的查找逻辑；空树 equal_range 两端都是 end。
- **测试与预期**：存在/不存在、首末、空树、返回迭代器距离、自定义比较器；与 `std::set` 对照，R01 不被只读操作改变。
- **完成物**：查询接口；提交建议 `feat(tree): complete lookup operations`。

## R16 set 外壳与比较器注入

- **目标**：用 rb_tree 实现公开 set。预计 2.5–4 h。
- **契约**：默认按 `<` 排序，支持自定义 Compare、构造/insert/emplace/erase/find/count/contains/equal_range/clear 和迭代器；迭代器只读。
- **注意点**：只写外壳复用树，不复制旋转代码；有状态比较器在拷贝/移动/swap 时保持一致；key 被 const 保护，避免用户修改破坏 BST。
- **测试与预期**：默认/范围/列表构造、升序/降序、自定义状态比较器、MoveOnly、接口返回类型；与 `std::set` 对照内容和返回位置，R01 每步通过。
- **完成物**：`set.hpp` 和公开测试；提交建议 `feat(set): implement ordered set wrapper`。

## R17 map 外壳、operator[] 与 at

- **目标**：在 rb_tree 上实现键值 map。预计 3–4 h。
- **契约**：value_type 为 `pair<const Key,T>`；operator[] 新键默认构造 mapped value、旧键不覆盖；at 未命中抛 `out_of_range`，迭代器允许修改 mapped value 但不允许修改 key。
- **注意点**：比较器只读取 key；节点构造支持 pair 转发，不要把 const key 当作可赋值字段；operator[] 的异常安全依赖完整插入路径。
- **测试与预期**：存在/不存在、默认 mapped、at 读写和越界、const key 类型静态检查、MoveOnly mapped、构造异常；与 `std::map` 对照键值和有序遍历。
- **完成物**：`map.hpp` 和基础 API；提交建议 `feat(map): implement ordered map basics`。

## R18 map 的 try_emplace 与 insert_or_assign

- **目标**：完成不重复构造和条件赋值语义。预计 2–3 h。
- **契约**：try_emplace 仅在键不存在时构造 mapped value；insert_or_assign 不存在则插入、存在则赋值；返回 pair 的 iterator/bool 正确。
- **注意点**：先查找再决定构造，不能先构造一个临时 mapped value 再丢弃；赋值异常时已有 mapped value 按类型自身语义处理，树结构不能损坏。
- **测试与预期**：新键/旧键、MoveOnly mapped、参数移动次数、mapped 构造异常和赋值异常、返回迭代器；与 `std::map` 对照，R01 和生命周期通过。
- **完成物**：高级修改器；提交建议 `feat(map): add try_emplace and insert_or_assign`。

## R19 红黑树综合压力、复杂度与迭代器验收

- **目标**：同时验证 set/map 和底层树，而非只验证演示样例。预计 4–6 h。
- **契约**：固定随机种子执行大量插入、删除、查找和赋值；与 `std::set/map` 对照内容，R01 检查每棵树；查找和修改比较次数与 O(log n) 目标一致。
- **注意点**：分别覆盖升序、降序、聚簇键、重复键和重复删除；测试比较器计数而不是时间；迭代器只验证标准保证和自身有效节点。
- **测试与预期**：set/map 各至少 2,000 次确定性操作、多次树清为空再重建、随机删除后重新插入、ASan/UBSan 无错误、存活计数归零、全量 `ctest` 绿。
- **完成物**：综合随机回归、复杂度记录；提交建议 `test(tree): add full red-black differential stress coverage`。

## R20 红黑树毕业验收与知识固化

- **目标**：形成别人可按步骤复现的毕业证据。预计 2–3 h。
- **契约**：从干净构建完成所有测试，文档明确红黑树五条性质、插入四类旋转、删除双黑四类处理、迭代器与异常保证。
- **注意点**：最终复核不是再抄一遍答案；检查测试是否真的含负例、是否曾自比恒真、是否有未处理警告或临时文件进入仓库。
- **测试与预期**：普通 Debug 和 `/tmp/c20-stl-asan-build` 均全绿；`git diff --check` 通过；roadmap 勾选 rb_tree、map、set，进度日志写明基线到毕业的证据；知识笔记至少覆盖旋转、删除双黑和 header 迭代器。
- **完成物**：最终文档提交，建议 `docs(tree): complete red-black tree milestone`。至此本手册 90 步完成。

---

## 5. 红黑树之后的可选扩展（不计入 90 步）

1. `multiset/multimap`：等价键插入位置、equal_range、删除一个与删除全部。
2. `set_union/set_intersection/set_difference/set_symmetric_difference/includes`：基于有序范围的双指针算法。
3. 节点句柄与 merge：跨容器节点转移，复用 list splice 的所有权经验。
4. 完整 allocator 模板参数与 propagate_on_container_* 语义。
5. 基准测试：只用于毕业后分析，不能替代正确性和复杂度计数。

## 6. 每阶段复盘记录模板

每阶段结束时，在 roadmap 进度日志和对应知识笔记中回答：

1. 本阶段最关键的一条内部不变式是什么？由哪些测试证明？
2. 哪一次异常注入暴露了真实 bug？根因和回滚边界是什么？
3. 哪些行为与 `std` 对照，哪些行为标准未规定、因此没有强行一致？
4. 哪个接口仍只有 basic guarantee，为什么？是否明确记录？
5. 普通构建、全量 `ctest`、ASan/UBSan 的命令和结果是什么？
6. 下一阶段最可能复用的工具是什么，复用时需要补哪类测试？

按此模板复盘，可以避免“代码过了但自己说不清为什么”的假毕业。
