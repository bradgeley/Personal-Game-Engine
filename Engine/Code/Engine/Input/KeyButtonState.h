// Bradley Christensen - 2022-2026
#pragma once



//----------------------------------------------------------------------------------------------------------------------
// A quick tap can be both just pressed and just released in the same frame
//
struct KeyButtonState
{
public:

	KeyButtonState() = default;
	~KeyButtonState() = default;

	bool IsPressed() const;
	bool WasJustPressed() const;
	bool WasJustReleased() const;
	void Reset();

	void Press();
	void Release();
	void OnNextFrame();

protected:

	bool m_isPressed = false;
	bool m_wasJustPressed = false;
	bool m_wasJustReleased = false;
};