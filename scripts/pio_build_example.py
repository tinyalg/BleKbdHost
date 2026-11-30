Import("env")
import os

sketch = env.GetProjectOption("custom_example", "")
if sketch:
    project_dir = env.subst("$PROJECT_DIR")
    sketch_path = os.path.join(project_dir, sketch)
    sketch_rel = sketch.replace("\\", "/")

    with open(sketch_path, "r", encoding="utf-8") as f:
        sketch_body = f.read()

    gen_dir = os.path.join(project_dir, ".pio", "active_example")
    os.makedirs(gen_dir, exist_ok=True)
    out_cpp = os.path.join(gen_dir, "example_main.cpp")

    # #line ディレクティブにより、コンパイルエラーの行番号を元の .ino に一致させる
    content = f'#line 1 "{sketch_rel}"\n{sketch_body}'
    if not os.path.exists(out_cpp) or open(out_cpp, "r", encoding="utf-8").read() != content:
        with open(out_cpp, "w", encoding="utf-8") as f:
            f.write(content)
