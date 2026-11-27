Gitlite 项目设计文档


一、架构
我对代码进行了如下拆分：

1. Repository.cpp：包含 init, add, commit, rm, status 等基础命令，以及全局的公共辅助函数（如 parseSnapshot、isFileIgnored）。

2. Commit.cpp / Commit.h：将一次提交抽象为 Commit 对象，负责自身信息的解析与格式化打印，并供 log 使用。

3. Log.cpp / Tag.cpp：引用与遍历，处理 log, global-log, tag 等与提交历史和引用相关的逻辑。

4. Branch.cpp / Checkout.cpp：分支与工作区管理，处理引用创建/删除，以及工作区快照的安全切换（checkout / reset）。

5. Merge.cpp：专门处理分支合并、最近公共祖先查找以及文件冲突标记的生成。

6. Remote.cpp：处理分布式仓库间的对象拷贝与跟踪分支更新。


二、类的定义与核心变量说明

1. class Commit (Commit.h)
作用：抽象一次提交对象，用于解耦提交信息的解析与日志输出。
核心变量：
hash：该提交的唯一SHA-1 ID。
parents：父提交哈希的列表。普通提交有1个，合并提交有2个，初始提交为空。
time：提交时的Unix时间戳。
message：提交消息。
工作原理：print()将时间戳转换为本地时区（EEE MMM dd HH:mm:ss yyyy Z），并处理合并提交的Merge:行。

2. class Repository (Repository.h)
作用：它封装对.gitlite目录的所有底层文件读写操作。
工作原理：不存储内部缓存状态，所有状态实时从.gitlite目录及文件系统中读取，保证了数据的一致性。


三、类的持久化实现

1. 目录结构
.gitlite/objects/：对象库。存储所有的blob（文件内容）和commit（提交记录）。

序列化方式：采用SHA-1哈希，文件内容的哈希值作为文件名，读取时利用 Utils::sha1 验证，实现内容寻址。

.gitlite/refs/heads/：分支引用，每个文件名为分支名，内容为它指向的commit哈希。

.gitlite/refs/tags/：标签引用，内容为commit哈希。

.gitlite/HEAD：当前引用，内容格式为ref: refs/heads/<current_branch>，指示当前所在的分支。

.gitlite/index：暂存区，用于记录下一次提交将要包含的文件状态。

2. 数据格式设计
Commit对象序列化：将 commit对象序列化为纯文本，格式为：parent1 parent2\n<时间戳>\n<提交消息>\n\n<文件快照>。
其中 <文件快照> 是逐行的filename hash文本，使用 std::map 保证序列化的确定性，不会因为哈希表的无序导致同一内容每次 SHA-1 不同。

暂存区 (Index) 序列化：格式为每一行filename hash。

如果文件是新增或修改，hash为文件内容的SHA-1。

如果文件被删除，hash被特殊标记为"DELETED"。