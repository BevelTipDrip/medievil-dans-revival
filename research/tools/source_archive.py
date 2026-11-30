"""The complete source of a release as one .tar.gz: the main repo at <commit> (without research/ and
docs/screenshots, which the build does not use) plus every submodule at the commit that <commit> pins, each under
<prefix>/<path>. usage: source_archive.py <repo> <commit> <prefix> <out.tar.gz>"""
import io, subprocess, sys, tarfile

repo, commit, prefix, out = sys.argv[1:5]


def git(*args, cwd=repo):
    return subprocess.run(['git', *args], cwd=cwd, check=True, capture_output=True).stdout


def add_archive(dst, data):
    with tarfile.open(fileobj=io.BytesIO(data), mode='r:') as src:
        for member in src.getmembers():
            if member.type == tarfile.XGLTYPE or member.name == 'pax_global_header':
                continue
            dst.addfile(member, src.extractfile(member) if member.isfile() else None)


with tarfile.open(out, 'w:gz', compresslevel=9) as dst:
    main = git('archive', '--format=tar', f'--prefix={prefix}/', commit, '--', '.', ':(exclude)research',
               ':(exclude)docs/screenshots')
    add_archive(dst, main)
    paths = git('config', '--file', '.gitmodules', '--get-regexp', r'submodule\..*\.path').decode().split('\n')
    for line in filter(None, paths):
        path = line.split(' ', 1)[1].strip()
        sha = git('ls-tree', commit, path).decode().split()[2]
        data = git('archive', '--format=tar', f'--prefix={prefix}/{path}/', sha, cwd=f'{repo}/{path}')
        add_archive(dst, data)
        print(f'{path} @ {sha[:9]}: {len(data) / 1e6:.1f} MB tar')
    print(f'main @ {commit[:9]}: {len(main) / 1e6:.1f} MB tar')
print('written', out)
