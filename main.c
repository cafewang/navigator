#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>  
#include <dirent.h>      // 新增：目录操作
#include <sys/stat.h>    // 新增：文件状态
#include <unistd.h>      // 新增：权限检查

char current_path[512] = "/";
struct dirent *file_buf[512];
char* file_info_buf[512];
int file_buf_len = 0;
int selected_line = 1;  // 当前选中的行，初始为第一行
int vertical_offset = 0; // 用于目录内容的滚动显示
char* err_msg = NULL; 

void onExit() {
    endwin();
    printf("Exited successfully.\n");
}

// 新增：在屏幕中央显示弹窗（支持多行）
void showPopup(const char *title, const char *message) {
    // 计算消息行数
    int message_lines = 1;
    const char *p = message;
    while (*p) {
        if (*p == '\n') message_lines++;
        p++;
    }
    
    // 根据内容动态计算弹窗高度
    int width = 50;
    int height = 5 + message_lines;  // 标题 1 + 边框 2 + 消息 + 提示 1 + 边框 1
    if (height > LINES - 2) height = LINES - 2;
    
    int starty = (LINES - height) / 2;
    int startx = (COLS - width) / 2;
    
    // 确保弹窗位置有效
    if (starty < 0) starty = 0;
    if (startx < 0) startx = 0;
    if (width > COLS) width = COLS;
    
    // 创建弹窗背景
    attron(A_REVERSE);
    for (int i = 0; i < height; i++) {
        mvhline(starty + i, startx, ' ', width);
    }
    attroff(A_REVERSE);
    
    // 绘制边框
    mvhline(starty, startx, ACS_HLINE, width);
    mvhline(starty + height - 1, startx, ACS_HLINE, width);
    mvvline(starty, startx, ACS_VLINE, height);
    mvvline(starty, startx + width - 1, ACS_VLINE, height);
    
    // 四个角
    mvaddch(starty, startx, ACS_ULCORNER);
    mvaddch(starty, startx + width - 1, ACS_URCORNER);
    mvaddch(starty + height - 1, startx, ACS_LLCORNER);
    mvaddch(starty + height - 1, startx + width - 1, ACS_LRCORNER);
    
    // 显示标题（居中）
    attron(A_BOLD);
    mvaddstr(starty + 1, startx + (width - strlen(title)) / 2, title);
    attroff(A_BOLD);
    
    // 显示多行消息
    char msg_copy[512];
    strncpy(msg_copy, message, sizeof(msg_copy) - 1);
    msg_copy[sizeof(msg_copy) - 1] = '\0';
    
    int current_line = starty + 3;
    char *line = strtok(msg_copy, "\n");
    while (line != NULL && current_line < starty + height - 2) {
        // 每行消息居中显示
        int len = strlen(line);
        if (len > width - 4) len = width - 4;  // 限制每行长度
        mvaddnstr(current_line, startx + (width - len) / 2, line, len);
        current_line++;
        line = strtok(NULL, "\n");
    }
    
    // 显示提示信息
    mvaddstr(starty + height - 2, startx + (width - 15) / 2, "按任意键继续");
    
    refresh();
    getch();  // 等待用户确认
}

// 新增：错误提示弹窗
void showErrorPopup(const char *message) {
    showPopup(" 错误提示 ", message);
}

void render() { 
    clear();
    // 显示标题
    attron(COLOR_PAIR(1) | A_BOLD);
    char title[512];
    snprintf(title, sizeof(title), "=== Current Directory \"%s\" ===", current_path);
    mvaddstr(0, 0, title);
    attroff(COLOR_PAIR(1) | A_BOLD);
    
    int line = 1;
    int max_lines = LINES - 1;  // 可用显示行数，去掉标题行
    
    // 读取并显示目录内容
    for (int i = 0; i < file_buf_len; i++) {
        if (line >= max_lines && i != file_buf_len - 1) {
            mvaddstr(line, 2, "...more content below");
            break;
        }
        if (selected_line == line + vertical_offset) {
            attron(A_REVERSE);  // 高亮当前行
            mvaddstr(line, 2, file_info_buf[i + vertical_offset]);
            attroff(A_REVERSE);
        } else {
            mvaddstr(line, 2, file_info_buf[i + vertical_offset]);
        }
        line++;
    }
    refresh();
}

int reload_current_path() { 
    DIR *dir;
    
    // 打开当前目录
    dir = opendir(current_path);
    if (dir == NULL) {
        char err_buf[512];
        snprintf(err_buf, sizeof(err_buf), "Error: Cannot open current directory %s", current_path);
        err_msg = err_buf;
        return -1;
    }
    
    // 读取目录内容
    struct dirent *entry;
    struct stat statbuf;
    file_buf_len = 0;
    while ((entry = readdir(dir)) != NULL) {
        file_buf[file_buf_len] = entry;
        // 构建完整路径以获取文件类型
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", current_path, entry->d_name);
        
        // 获取文件类型标识
        char type_char = ' ';
        if (stat(path, &statbuf) == 0) {
            if (S_ISDIR(statbuf.st_mode)) {
                type_char = 'd';  // 目录
            } else if (S_ISREG(statbuf.st_mode)) {
                type_char = '-';  // 普通文件
            } else if (S_ISLNK(statbuf.st_mode)) {
                type_char = 'l';  // 符号链接
            }
        }
        file_info_buf[file_buf_len] = malloc(strlen(entry->d_name) + 5);
        snprintf(file_info_buf[file_buf_len], strlen(entry->d_name) + 5, "[%c] %s", type_char, entry->d_name);
        file_buf_len++;
    }
    
    closedir(dir);
    return 0;
}

int main() {
    // Set the locale for proper UTF-8 support
    setlocale(LC_ALL, "");

    // Initialize ncurses
    initscr();            // Start curses mode
    start_color();
    use_default_colors();
    init_pair(1, COLOR_BLACK, COLOR_YELLOW);  // 定义颜色对：黄底黑字
    cbreak();             // Disable line buffering
    noecho();             // Don't echo input characters
    keypad(stdscr, TRUE); // Enable special keys (like arrow keys)
    clear();              // Clear the screen

    if (reload_current_path() == -1) {
        showErrorPopup(err_msg);
        onExit();
        return 1;
    }

    render();

    // Wait for user input
    int ch;
    while (ch = getch()) {
        if (ch == 'q' || ch == 'Q') {
            onExit();
            break;
        } else if (ch == KEY_UP) {
            if (selected_line > 1) {
                selected_line--;
                if (selected_line < vertical_offset + 1) {
                    vertical_offset--;
                }
                render();
            }
        } else if (ch == KEY_DOWN) {
            if (selected_line < file_buf_len) {
                selected_line++;
                if (selected_line > vertical_offset + LINES - 2) {
                    vertical_offset++;
                }
                render();
            }
        } else if (ch == KEY_RIGHT) {
            // Handle right arrow key
            if (file_buf[selected_line - 1]->d_type == DT_DIR) {
                // 进入目录
                char *dir_name = file_buf[selected_line - 1]->d_name;
                if (strcmp(dir_name, ".") == 0) {
                    // do nothing
                } else if (strcmp(dir_name, "..") == 0) {
                    // 获取上级目录
                    char *last_slash = strrchr(current_path, '/');
                    if (last_slash != NULL && last_slash != current_path) {
                        *last_slash = '\0';
                    } else {
                        strncpy(current_path, "/", 1);
                        current_path[1] = '\0';
                    }
                } else {
                    char new_path[512];
                    if (strcmp(current_path, "/") == 0) {
                        snprintf(new_path, sizeof(new_path), "/%s", dir_name);
                    } else {
                        snprintf(new_path, sizeof(new_path), "%s/%s", current_path, dir_name);
                    }
                    strncpy(current_path, new_path, sizeof(new_path) - 1);
                    current_path[sizeof(current_path) - 1] = '\0';
                }

                if (reload_current_path() == -1) {
                    showErrorPopup(err_msg);
                    onExit();
                    return 1;
                }
                selected_line = 1; // Reset selected line
                vertical_offset = 0; // Reset vertical offset
                render();
            }
        } else if (ch == KEY_LEFT) {
            // 获取上级目录
            char *last_slash = strrchr(current_path, '/');
            if (last_slash != NULL && last_slash != current_path) {
                *last_slash = '\0';
            } else {
                strncpy(current_path, "/", 1);
                current_path[1] = '\0';
            }

            if (reload_current_path() == -1) {
                showErrorPopup(err_msg);
                onExit();
                return 1;
            }
            selected_line = 1; // Reset selected line
            vertical_offset = 0; // Reset vertical offset
            render();
        } else {
            showErrorPopup("Invalid input");
            clear();
            render();
        }
    }
}