# 项目路线图：通往 MyTinySTL 规模

## 目标与毕业线

**目标**：手写 C++20 mini-STL，规模对齐 [Alinshans/MyTinySTL](https://github.com/Alinshans/MyTinySTL)
（11 容器 + 完整算法库），但全程 C++20 风格（concepts/requires/`if constexpr`）。

**毕业线**：11 容器（vector、list、deque、stack、queue、priority_queue、map、set、
unordered_map、unordered_set、basic_string）+ 核心算法库（排序/查找/堆/集合/数值），
每个组件都有 std 对照测试。

**策略**：
- MyTinySTL 当**目录**不当代码——逐组件对齐清单，每行自己写；
- type_traits 深度已反超目标（对方是 906B 迷你版），保持现有手写深度；
- 测试纪律不降：真 STL 永远当裁判。

预计周期：6-9 个月（每天 1-2 小时）。

---

## 阶段一：type_traits 手写核心（已完成）

| 状态 | 内容 | 备注 |
|---|---|---|
| ✅ | `integral_constant` / `bool_constant` / `true_type` / `false_type` | |
| ✅ | `is_same`（+ `_v`） | |
| ✅ | `is_void`、`is_null_pointer` | 含 cv 四组合特化及测试 |
| ✅ | `is_const`、`is_volatile` | 顶层/底层判定及测试 |
| ✅ | `remove_const` | 变换型 trait 首个，含完整测试矩阵 |
| ✅ | `add_const` | 单主模板，无需偏特化 |
| ✅ | `remove_volatile` | `remove_const` 的换字克隆 |
| ✅ | `remove_reference` | 双偏特化（`T&`/`T&&`） |
| ✅ | `add_lvalue_reference`、`add_rvalue_reference` | 单主模板，引用折叠兜底 |
| ✅ | `is_array` | 偏特化 `T[N]` / `T[]`，含多维数组与指针反例 |
| ✅ | `rank` | 已知/未知长度数组的递归维度计算，含 std 对照 |
| ✅ | `extent` | 查询指定维度的长度，含未知长度、多维与越界测试 |
| ✅ | `conditional` | 编译期类型二选一，含双向选择与 std 对照 |
| ✅ | `enable_if` | `true` 提供类型、`false` 触发 SFINAE，含重载选择测试 |
| ✅ | 类型清单手写 `is_integral` | C++20 标准整数类型 + cv 转发，不碰内建 |
| ✅ | `is_floating_point`、`is_arithmetic`、`is_signed` | 浮点清单、算术组合、有符号值判定，含 std 对照 |

## 阶段二：内存与构造（已完成）

vector 的本质是"裸内存 + 在这块内存上构造对象"，先造工具：

- ✅ `allocator` 基础版：`operator new/delete` 封装，验证分配/释放不构造或析构对象
- ✅ `construct_at` / `destroy_at`：placement new + 显式析构，含参数转发与 std 对照
- ✅ `uninitialized_fill`：连续构造一批对象，含计数与 std 对照
- ✅ `uninitialized_copy` / `uninitialized_move`：实现与 memory 测试通过，全量 `ctest` 验证绿
- ✅ 计数类型测试工具（构造/析构次数、拷贝/移动追踪）——写 vector 时一直用
- ⬜ 进阶选做：内存池（MyTinySTL `alloc.h` 对应物，自由链表按 size 分级）

## 阶段三：iterator + util（已完成）

- ✅ `util`：`pair`、`move`、`forward`、`swap`（MyTinySTL `util.h` 对应物）
  - ✅ `move`：返回类型/const 保持/noexcept/移动计数/std 对照全过
  - ✅ `forward`：双重载 + `is_lvalue_reference` 守卫 + 四组 std 对照与移动/别名行为测试
  - ✅ `swap`：move 三次搬运,仅移动类型零拷贝对账(moves==3/构造==3/析构==1),自交换安全
  - ✅ `pair`：万能引用两参转发 + 跨类型拷贝/移动构造;引用成员(别名/重绑定/无默认构造)语义实测
- ✅ 迭代器标签体系（`input_iterator_tag` → `contiguous_iterator_tag`，含 `output_iterator_tag`）
- ✅ `iterator_traits`：主模板 + `T*`/`const T*` 特化，指针与类迭代器平权
- ✅ `reverse_iterator`：算术与比较、跨类型 const 转换、迭代器距离，含 `distance`/`advance` 协作及 std 对照
- ✅ `distance` 基础版：input/forward 线性遍历，random_access 差值；含自定义 forward 与指针/std 对照
- ✅ `advance` 基础版

## 阶段四：vector + algobase（第一个容器）

- ⬜ vector：三根指针结构、构造五件套、访问、修改、容量、迭代器
  - ✅ 类型别名、默认构造、析构、填充构造（含零元素与异常回滚）
  - ✅ `initializer_list` 构造：支持不同元素列表与空列表，拷贝异常时回滚，含生命周期及 std 对照
  - ✅ `swap` / 拷贝构造 / 移动构造 / 拷贝赋值 / 移动赋值：覆盖所有权转移、深拷贝、自赋值、空容器和异常回滚
  - ✅ `empty` / `size` / `capacity`
  - ✅ `reserve`：扩容迁移、移动不 `noexcept` 时退拷贝、异常回滚与旧资源释放，含生命周期及 std 对照
  - ✅ `push_back`：左值/右值双重载，容量增长溢出保护，扩容/构造异常 strong guarantee，含生命周期、MoveOnly、自引用及 std 对照
  - ✅ `emplace_back`：可变参数完美转发与原位构造，扩容时先构造新尾部再迁移旧前缀，覆盖 MoveOnly、自引用、分段异常回滚及 std 对照
  - ✅ `emplace`（任意位置）：多参数完美转发，覆盖头部/中间/尾部、容量内/扩容、MoveOnly、自引用参数及异常回滚
  - ✅ `insert`（单元素）：左值/右值重载，覆盖头部/中间/尾部、容量内/扩容、自引用、MoveOnly、异常回滚、生命周期及 std 对照
  - ✅ `insert`（重复值）：支持零计数、尾部/中间/扩容插入，区分活对象赋值与裸内存构造，覆盖自引用、大批量及分段异常回滚
  - ✅ `insert`（范围）：单遍暂存输入范围，支持头部/中间/尾部、容量内/扩容、input iterator 及分段异常回滚
  - ✅ `max_size` / `pop_back` / `clear`：接口与 std 对齐，覆盖空/非空、生命周期、异常安全及 std 对照
  - ✅ `resize`：默认/填充双重载，覆盖缩容、容量内/重新分配扩容、MoveOnly、自引用、异常回滚、生命周期及 std 对照
  - ✅ `data`：const/非 const 双重载，覆盖元素读写、空容器及 std 类型/noexcept 对照
  - ✅ `operator[]`：const/非 const 双重载，覆盖引用读写及 std 类型/noexcept 对照
  - ✅ `front` / `back`：const/非 const 重载，覆盖首尾引用读写、单元素及 std 对照
  - ✅ `at` / `begin` / `end` / `cbegin` / `cend`：覆盖 const 正确性、越界异常、引用读写、正向遍历、单/空容器及 std 对照
- ⬜ 关键概念：RAII 五法则、扩容策略、异常安全（移动不 noexcept 时退拷贝）
- ⬜ `algobase`：`copy` / `fill` / `max` / `min` / `lexicographical_compare`
- ⬜ 验收：每个操作与 `std::vector` 逐条对照，`ctest` 全绿

## 阶段五：list + deque + 容器适配器

- ⬜ list：节点结构 + 哨兵、真·迭代器类、`insert`/`erase`/`splice`（进阶）
- ⬜ **deque**：分段连续结构（MyTinySTL 版 35KB，隐藏硬骨头，留足时间）
- ⬜ stack / queue / priority_queue（容器适配器，基于 deque/vector）
- ⬜ `heap_algo`：`push_heap` / `pop_heap` / `make_heap` / `sort_heap`

## 阶段六：hashtable → unordered_map / unordered_set

- ⬜ 开链哈希表：桶数组 + 节点 + `rehash` + `load_factor`
- ⬜ `unordered_map` / `unordered_set` 外壳（哈希 + 迭代器包装）
- ⬜ `functional`：常用哈希函数对象

## 阶段七：rb_tree → map / set（全场最大单体）

- ⬜ 红黑树：节点、插入（变色+旋转）、删除（双倍黑处理）、迭代器
- ⬜ `map` / `set` / `multimap` / `multiset`（选做后两个）
- ⬜ `set_algo`：集合运算（`set_union` / `set_intersection` 等）

## 阶段八：basic_string

- ⬜ 动态字符串：SSO（短字符串优化）可选、COW 不做
- ⬜ 与 `std::string` 行为对照测试

## 阶段九：算法库收尾

- ⬜ `algo.h` 对应物：排序家族（quicksort/merge/intro 简化）、二分查找家族、`find` 家族
- ⬜ `numeric`：`accumulate` / `iota` / 相邻差分
- 原则：不攒到最后——排序/查找在 vector 毕业后就分批落地

---

## 贯穿规则

1. **每完成一个 trait / 一个操作就提交一次**——节奏感比速度重要；
2. **真 STL 永远当裁判**：行为对照 `std::vector`，类型检查用 `std::is_same_v`；
3. C++20 的写法：接口约束用 concepts/requires，能用 `if constexpr` 就不用 tag dispatch；
4. 每周日更新本文档勾选状态，可视化进度；
5. MyTinySTL 是目录不是答案：任何组件先出任务书、自己实现、测试驱动。

---

## 规模对照（2026-11-04 重定标）

| | 目标（MyTinySTL） | 当前 |
|---|---|---|
| 容器 | 11 个 | 0 |
| 数据结构 | rb_tree + hashtable | 0 |
| 算法 | 5 个头文件（algo 80KB） | 0 |
| 基础设施 | 迷你 traits | traits 深度已反超 ✅ |
| 测试 | 功能测试框架 | static_assert 裁判体系（更高标准）✅ |

---

## 进度日志

| 日期 | 里程碑 |
|---|---|
| 2026-10-26 | 项目初始化 |
| 2026-10-27 | `integral_constant` 及测试 |
| 2026-10-28 | `bool_constant`/`true_type`/`false_type`、`is_same`；路线图定稿 |
| 2026-10-29 | `is_same_v` 变量模板；补 `inline` 知识点文档 |
| 2026-10-30 | `is_void`/`is_null_pointer` 补 cv 特化及测试；`is_const` 偏特化 |
| 2026-10-31 | `is_const`/`is_volatile` 毕业；顶层/底层 const 文档（钥匙与封条） |
| 2026-11-01 | `remove_const` 首个变换型 trait；确立 AGENTS.md 教学约定 |
| 2026-11-02 | `add_const`（单主模板）；cv 家族混测边角补齐 |
| 2026-11-03 | `remove_volatile` 毕业；`typename` 依赖名原理吃透 |
| 2026-11-04 | `remove_reference` 毕业；引用/typename 笔记；OOP 系列文档；**目标重定标 MyTinySTL，路线图重排** |
| 2026-11-04 | `add_lvalue_reference`/`add_rvalue_reference` 毕业（引用折叠） |
| 2026-11-01 | `is_array` 毕业：覆盖定长/不定长、多维数组与指针反例 |
| 2026-11-01 | `rank` 毕业：编译期递归计算数组维度，覆盖指针/数组差异 |
| 2026-11-01 | `extent` 毕业：数组三件套完成，覆盖多维、未知长度与越界维度 |
| 2026-11-01 | `conditional` 毕业：通过主模板/false 偏特化完成编译期类型选择 |
| 2026-11-01 | `enable_if` 毕业：理解并验证 SFINAE 重载退出机制 |
| 2026-11-01 | `is_integral` 毕业：手写 C++20 标准整数类型清单与 cv 转发 |
| 2026-11-01 | 数值分类 trait 补齐，**阶段一完成**；下一阶段进入内存与对象构造 |
| 2026-11-01 | **阶段二启动**：建立 `memory` 模块与独立测试目标 |
| 2026-11-01 | `allocator` 基础版毕业：原始内存分配/释放，构造与析构计数为零 |
| 2026-11-03 | `construct_at`/`destroy_at` 毕业：验证参数转发与对象生命周期 |
| 2026-11-03 | `uninitialized_fill` 毕业：修复手写计数类型缺少拷贝构造统计 |
| 2026-11-07 | `uninitialized_copy`/`uninitialized_move` 实现及 memory 对照测试通过；**阶段三启动**，全量构建验证待修复 |
| 2026-11-08 | 全量 `ctest` 绿，**阶段二收官**；`move` 毕业（类型/noexcept/移动计数/std 对照）；clangd 工具链修通（compile_commands + `.clangd`） |
| 2026-11-08 | 补 `is_lvalue_reference`/`is_rvalue_reference`（阶段一清单外补漏）；`forward` 毕业：双重载 + 守卫（右值冒充左值编译期拦截，实证 `static assertion failed`） |
| 2026-11-08 | `swap` 毕业：三次搬运零拷贝；`move_only_object` 补移动赋值成为完整仅移动类型（踩中"声明拷贝构造抑制移动赋值自动生成"规则）；模板推导/引用折叠专项讲解 |
| 2026-11-08 | `pair` 毕业：万能引用转发构造;引用成员语义实战(移动后源被掏空/悬垂访问假象期/析构对账用块作用域);**util 四件套(move/forward/swap/pair)齐备** |
| 2026-11-13 | 迭代器标签体系 + `iterator_traits` 毕业（含 `T*`/`const T*` 特化，让指针与类迭代器平权）；tag dispatch 重载分发实证（能者多劳、菜者兜底） |
| 2026-11-14 | `distance` 基础版毕业：input/forward 线性遍历、random_access 差值；自定义 forward 与指针/std 对照，全量 `ctest` 绿；GDB 实战定位测试迭代器 `operator!=` 返回值反转 |
| 2026-11-15 | `advance` 基础版毕业：input/forward 正向、bidirectional 正负、random_access 常数位移；补齐返回类型与 std 对照测试，全量 `ctest` 绿 |
| 2026-11-18 | `reverse_iterator` 毕业：补齐算术/比较、跨类型 const 转换、迭代器距离及 `n + it`，验证 `distance`/`advance` 协作；全量 `ctest` 绿，**阶段三完成** |
| 2026-11-23 | `vector` 填充构造毕业：支持零元素与拷贝构造，构造异常时回滚已构造元素并释放内存；补齐生命周期计数及 std 对照，全量 `ctest` 绿 |
| 2026-11-23 | `vector::data` 毕业：const/非 const 双重载，覆盖元素读写、空容器及 std 类型/noexcept 对照；全量 `ctest` 绿 |
| 2026-11-23 | `vector::operator[]` 毕业：const/非 const 双重载，验证元素读取、引用修改及 std 类型/noexcept 对照；全量 `ctest` 绿 |
| 2026-11-23 | `vector::front`/`back` 毕业：覆盖首尾元素引用读写、const 重载、单元素及 std 类型/noexcept 对照；全量 `ctest` 绿 |
| 2026-11-24 | `vector` 初始化列表构造毕业：支持不同元素列表与空列表，拷贝构造异常时回滚已构造元素并释放内存；补齐生命周期及 std 对照，全量 `ctest` 绿 |
| 2026-11-24 | `vector` 增加 `at` 与正向迭代器基础实现：越界异常、非 const 遍历及部分 std 对照通过；const、空容器和 `cbegin`/`cend` 测试待补 |
| 2026-11-24 | `vector` 访问与正向迭代器测试收尾：补齐 `at` const/引用写入/三类越界与状态不变，`begin`/`end` const/范围 for/单空容器及 `cbegin`/`cend` 只读遍历；全量 `ctest` 绿 |
| 2026-11-24 | `vector` 所有权接口毕业：`swap`、拷贝/移动构造与赋值覆盖深拷贝、资源接管、自赋值、空容器和异常安全；修复委托拷贝构造回滚后指针未置空导致的重复释放，全量 `ctest` 绿 |
| 2026-11-24 | `vector` 容量阶段检查点：增加 `max_size`、空容器 `size`/`capacity` 保护、`reserve` 入口检查及 `pop_back`；扩容主体与测试待补，全量 `ctest` 绿 |
| 2026-11-25 | `vector::reserve` 毕业：支持容量预留、移动不 `noexcept` 时退拷贝、迁移异常回滚及旧资源释放；覆盖空/非空扩容、不重新分配、超大请求、生命周期和 `MoveOnly` 模板分支，全量 `ctest` 绿 |
| 2026-11-25 | `vector::push_back` 毕业：左值/右值双重载，容量增长溢出保护（`capacity()*2` 回绕修复），扩容/构造异常 strong guarantee；覆盖接口、基础插入、左值/右值、MoveOnly、容量增长、生命周期、异常安全及自引用，全量 `ctest` 绿 |
| 2026-11-25 | `vector::pop_back`/`clear` 毕业：接口与 std 对齐（修正 `pop_back` 多余的 `noexcept`），覆盖空/非空、生命周期、capacity 不变及 std 对照，全量 `ctest` 绿 |
| 2026-11-27 | `vector::resize` 毕业：默认/填充双重载覆盖缩容、容量内/重新分配扩容、MoveOnly、自引用、异常回滚及生命周期；补齐填充重载接口、长度错误和 std 对照测试，全量 `ctest` 绿 |
| 2026-11-27 | `vector::emplace_back` 毕业：实现可变参数完美转发与原位构造；扩容时先构造新尾部再迁移旧前缀，分段处理构造异常回滚；覆盖接口、容量增长、MoveOnly、自引用和生命周期，全量 `ctest` 绿 |
| 2026-12-08 | `vector::insert` 单元素重载毕业：完成左值/右值、头部/中间/尾部及容量内/扩容分支；统一前缀、新元素、后缀迁移与异常回滚，覆盖自引用、MoveOnly、生命周期及异常测试，全量 `ctest` 绿 |
| 2026-12-12 | `vector::emplace` 任意位置毕业：支持多参数完美转发、头部/中间/尾部及容量内/扩容分支，覆盖 MoveOnly、自引用参数与异常回滚，全量 `ctest` 绿 |
| 2026-12-13 | `vector::insert` 重复值毕业：完成零计数、尾部/中间/扩容插入及大批量容量计算；区分活对象赋值与裸内存构造，覆盖自引用和分段异常回滚 |
| 2026-12-13 | `vector::insert` 范围插入毕业：单遍暂存输入并移动构造，覆盖空范围、头/中/尾、容量内/扩容、input iterator 和异常回滚，全量 `ctest` 绿 |
