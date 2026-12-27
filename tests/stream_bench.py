"""Time the streaming test ROM and verify each decoded frame in the test core."""
from bench_display import run

if __name__ == '__main__':
    run('StreamBench.z64', ('new frame pairs', 'sequential updates', 'Sea Map sheets', 'Bag icons', 'NPC packets',
                            'room atlases', 'Yambera atlases', 'story, Bag and Dex rows',
                            'district collision grids'))
