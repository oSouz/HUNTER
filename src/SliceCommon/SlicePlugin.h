#pragma once

#include <FFGLSDK.h>

#include "SliceRuntime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace chaser
{
/**
 * Small shared base for the slice effects and sources.
 *
 * It owns the XML runtime, binds the four slice textures and lets each plugin
 * add its own parameters, shader and extra textures. Effects get the incoming
 * image on unit 0; sources have no input.
 */
template< typename Base, bool NeedsInput >
class SlicePlugin : public Base
{
public:
	SlicePlugin() :
		Base( false )
	{
		// 0 = all slices, 1..N = only that slice. The display name is resolved
		// from chaser.xml in GetParameterDisplay().
		this->AddParam( ffglqs::ParamRange::CreateInteger( "Slice", 0, { 0.0f, 64.0f } ) );
	}

	FFResult Init() override
	{
		if( !m_runtime.Init() )
			return FF_FAIL;
		if( !InitExtra() )
			return FF_FAIL;
		return FF_SUCCESS;
	}

	void Update() override
	{
		bool force = m_forceReload;
		if( auto trigger = this->GetParam( "Reload" ); trigger && trigger->GetValue() > 0.5f )
			force = true;

		if( force )
		{
			m_forceReload = false;
			m_runtime.Tick( this->timeNow, true );
		}
		else
		{
			m_runtime.Tick( this->timeNow, false );
		}

		UpdateSlices();
		ApplySliceTarget();
		m_runtime.UploadOpacity();
		this->shader.Set( "uHasData", m_runtime.loaded() ? 1.0f : 0.0f );
	}

	FFResult Render( ProcessOpenGLStruct* inputTextures ) override
	{
		if constexpr( NeedsInput )
		{
			if( !inputTextures || inputTextures->numInputTextures < 1 ||
				inputTextures->inputTextures[ 0 ] == nullptr )
				return FF_FAIL;
		}

		GLint previousActive = 0;
		glGetIntegerv( GL_ACTIVE_TEXTURE, &previousActive );

		TextureBinding bindings[ 8 ];
		int count = 0;

		if constexpr( NeedsInput )
			bindTexture( bindings[ count++ ], GL_TEXTURE0, inputTextures->inputTextures[ 0 ]->Handle );

		bindTexture( bindings[ count++ ], GL_TEXTURE1, m_runtime.idTexture() );
		bindTexture( bindings[ count++ ], GL_TEXTURE2, m_runtime.maskTexture() );
		bindTexture( bindings[ count++ ], GL_TEXTURE3, m_runtime.geometryTexture() );
		bindTexture( bindings[ count++ ], GL_TEXTURE4, m_runtime.opacityTexture() );

		if constexpr( NeedsInput )
		{
			this->shader.Set( "inputTexture", 0 );
			const FFGLTexCoords maxCoords = GetMaxGLTexCoords( *inputTextures->inputTextures[ 0 ] );
			this->shader.Set( "maxUV", maxCoords.s, maxCoords.t );
		}

		this->shader.Set( "sliceIdTex", 1 );
		this->shader.Set( "sliceMaskTex", 2 );
		this->shader.Set( "sliceGeomTex", 3 );
		this->shader.Set( "sliceOpacityTex", 4 );
		this->shader.Set( "uHasData", m_runtime.loaded() ? 1.0f : 0.0f );

		BindExtra();
		SetExtraUniforms();
		this->quad.Draw();
		UnbindExtra();

		for( int i = count - 1; i >= 0; --i )
			restoreTexture( bindings[ i ] );
		glActiveTexture( previousActive );

		return FF_SUCCESS;
	}

	void Clean() override
	{
		CleanExtra();
		m_runtime.Clean();
	}

	char* GetParameterDisplay( unsigned int index ) override
	{
		if( index < this->params.size() && this->params[ index ]->GetName() == "Slice" )
		{
			const int target = sliceTarget();
			if( target <= 0 )
				return const_cast< char* >( "All" );

			const auto& data = m_runtime.data();
			if( m_runtime.loaded() && target <= static_cast< int >( data.slices.size() ) )
			{
				static char buffer[ 128 ] = {};
				const auto& slice = data.slices[ static_cast< size_t >( target - 1 ) ];
				std::snprintf( buffer, sizeof( buffer ), "%s", slice.name.empty() ? slice.uniqueId.c_str() : slice.name.c_str() );
				return buffer;
			}
		}

		if( index < this->params.size() && this->params[ index ]->GetName() == "Sequence" )
		{
			const auto& data = m_runtime.data();
			if( m_runtime.loaded() && !data.sequences.empty() )
			{
				int sequenceIndex = static_cast< int >( std::lround( this->params[ index ]->GetValue() ) );
				sequenceIndex = std::clamp( sequenceIndex, 0, static_cast< int >( data.sequences.size() ) - 1 );

				static char buffer[ 128 ] = {};
				std::snprintf( buffer, sizeof( buffer ), "%s", data.sequences[ sequenceIndex ].name.c_str() );
				return buffer;
			}
		}

		return ffglqs::Plugin::GetParameterDisplay( index );
	}

protected:
	/** Call from the derived constructor after adding the plugin's params. */
	void Configure( const char* fragmentShader )
	{
		this->SetFragmentShader( fragmentShader );
	}

	/** 0 = all slices, 1..N = one specific slice. */
	int sliceTarget()
	{
		auto param = this->GetParam( "Slice" );
		return param ? static_cast< int >( std::lround( param->GetValue() ) ) : 0;
	}

	/** Keeps only the chosen slice in the shared opacity row. */
	void ApplySliceTarget()
	{
		const int target = sliceTarget();
		if( target <= 0 )
			return;

		auto& opacity = m_runtime.opacity();
		for( int i = 0; i < static_cast< int >( opacity.size() ); ++i )
			if( i != target - 1 )
				opacity[ static_cast< size_t >( i ) ] = 0.0f;
	}

	/**
	 * Default: evaluate the XML sequence with the Sequence/Step/Echoes/Envelope
	 * params. Plugins without a sequence show every slice.
	 */
	virtual void UpdateSlices()
	{
		auto value = [ this ]( const char* name, float fallback ) {
			auto param = this->GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		if( this->GetParam( "Sequence" ) && this->GetParam( "Step" ) )
		{
			const int sequenceIndex = static_cast< int >( std::lround( value( "Sequence", 0.0f ) ) );
			const float step = std::clamp( value( "Step", 0.0f ), 0.0f, 0.999999f );
			const float echoes = std::clamp( value( "Echoes", 0.0f ), 0.0f, 1.0f );
			const int envelope = static_cast< int >( std::lround( value( "Envelope", 0.0f ) ) );
			m_runtime.ComputeSequence( sequenceIndex, step, echoes, envelope );
		}
		else
		{
			m_runtime.SetAllOpacity( 1.0f );
		}
	}

	virtual bool InitExtra()
	{
		return true;
	}
	virtual void CleanExtra() {}
	virtual void BindExtra() {}
	virtual void UnbindExtra() {}
	virtual void SetExtraUniforms() {}

	SliceRuntime& Runtime()
	{
		return m_runtime;
	}
	const SliceRuntime& Runtime() const
	{
		return m_runtime;
	}

private:
	SliceRuntime m_runtime;
	bool m_forceReload = true;
};

using SliceEffect = SlicePlugin< ffglqs::Effect, true >;
using SliceSource = SlicePlugin< ffglqs::Source, false >;

}//End namespace chaser
